#!/usr/bin/env python3
"""Build Caduceus on OMKit 0.3.0 (omkit3/README.md): OMKit at the pinned commit with omkit3/patches, its core (release
and debug), the CADDRV platform extension (omkit3/ext/caddrv), the Caduceus modules of omkit3/modules named in
omkit3/MODULES (native 0.3.0 modules on CADDRV's service), OMKit's own modules in omkit3/UPSTREAM_MODULES, and one card
folder per omkit3/cards/*.ini (a release card and a debug card for the camera card). Nothing here is camera-tested.

    python3 omkit3/build.py OUT [--src URL_OR_DIR] [--tc PREFIX] [--test]

OUT/OMKit              the checkout: the pin, then omkit3/patches/*.patch with git am (reset on every run)
OUT/modules, OUT/debug/modules   NAME.OMM and CADDRV.OMX of each kind
OUT/card-<name>        OMKIT/CORE.BIN, OMKIT/EXT/CADDRV.OMX, OMKIT/MODULES/*.OMM, OMKIT/OMKIT.INI (+ the cards' files)
OUT/card-camera-debug  the camera card with the debug core, CADDRV and modules (OMK_DEBUG)
OUT/manifest.json      pin, patches, SHA-256 and size of every file built

--test   OMKit's host tests (release and debug) and each module's tests/test_*.c (against OMKit's SDK and caddrv.h) first
"""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
UPSTREAM = 'https://github.com/necrostaz/omkit'
GIT_ID = ['-c', 'user.name=caduceus-omkit', '-c', 'user.email=caduceus-omkit@localhost']
sys.path.insert(0, str(ROOT / 'omkit'))
import build as build020                    # noqa: E402  the 0.2.0 line's helpers (cards' files, films)


def run(cmd, cwd=None, quiet=False):
    return build020.run(cmd, cwd=cwd, quiet=quiet)


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def patches():
    return sorted((HERE / 'patches').glob('[0-9][0-9][0-9][0-9]-*.patch'))


def listed(name):
    lines = (HERE / name).read_text().splitlines()
    return [line.split() for line in lines if line.strip() and not line.startswith('#')]


def build_id(pin):
    h = hashlib.sha256(pin.encode())
    for patch in patches():
        h.update(patch.read_bytes())
    for f in sorted((HERE / 'ext').rglob('*')) + sorted((HERE / 'modules').rglob('*')):
        if f.is_file():
            h.update(f.read_bytes())
    return f'caduceus3-{patches()[-1].name[:4]}-{h.hexdigest()[:8]}'


def checkout(out, src, pin):
    repo = out / 'OMKit'
    if not (repo / '.git').is_dir():
        run(['git', 'clone', '-q', src, repo])
    if subprocess.run(['git', 'cat-file', '-e', pin + '^{commit}'], cwd=repo, capture_output=True).returncode:
        run(['git', 'fetch', '-q', src, pin], cwd=repo)
    if (repo / '.git' / 'rebase-apply').exists():
        run(['git', 'am', '--abort'], cwd=repo)
    run(['git', 'checkout', '-q', '-f', '--detach', pin], cwd=repo)
    run(['git', 'clean', '-q', '-fdx', '-e', 'toolchain/'], cwd=repo)
    run(['git', *GIT_ID, 'am', '-q', '--committer-date-is-author-date', *patches()], cwd=repo)
    head = run(['git', 'rev-parse', 'HEAD'], cwd=repo, quiet=True).strip()
    print(f'OMKit {head[:12]}: pin {pin[:12]} + {len(patches())} patch(es)')
    return repo


def host_tests(repo, out, tc):
    failed = []
    for kind in ('release', 'debug'):
        log = run(['make', '-s', 'test-host', f'BUILD={kind}', f'TC={tc}'], cwd=repo, quiet=True)
        oks = sum(1 for line in log.splitlines() if line.startswith('  ok'))
        fails = [line.strip() for line in log.splitlines() if line.startswith('  FAIL')]
        print(f'host tests ({kind}): {oks} ok, {len(fails)} failed')
        failed += [f'{kind}: {f}' for f in fails] + ([] if oks else [f'{kind}: no test ran'])
    for (name,) in listed('MODULES'):
        for test in sorted((HERE / 'modules' / name / 'tests').glob('test_*.c')):
            exe = out / 'module-tests' / f'{name}-{test.stem}'
            exe.parent.mkdir(parents=True, exist_ok=True)
            run([os.environ.get('HOST_CC', 'gcc'), '-std=c99', '-O1', '-Wall', '-Wextra', '-Werror',
                 '-I', repo / 'src/sdk/include', '-I', HERE / 'ext/caddrv', '-I', HERE / 'ext/cadfind', '-I', test.parent.parent, test, '-o', exe],
                quiet=True)
            r = subprocess.run([str(exe)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            if r.returncode or r.stdout.strip() != 'ok':
                failed.append(f'module {name}: {test.stem}: ' + r.stdout.strip().replace('\n', '; '))
            else:
                print(f'module test {name}: {test.stem[5:]}: ok')
    for test in sorted((HERE / 'ext').glob('*/tests/test_*.c')):  # the extensions' own: their claims against their code
        ext, name = test.parent.parent, test.parent.parent.name.upper()
        exe = out / 'module-tests' / f'{ext.name}-{test.stem}'
        exe.parent.mkdir(parents=True, exist_ok=True)
        run([os.environ.get('HOST_CC', 'gcc'), '-std=c99', '-O1', '-Wall', '-Wextra', '-Werror',
             '-I', repo / 'src/sdk/include', '-I', repo / 'src/ext/include', '-I', ext, f'-DCLAIMS="{ext / "res/claims.txt"}"', test, '-o', exe],
            quiet=True)
        r = subprocess.run([str(exe)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if r.returncode or r.stdout.strip() != 'ok':
            failed.append(f'extension {name}: {test.stem}: ' + r.stdout.strip().replace('\n', '; '))
        else:
            print(f'extension test {name}: {test.stem[5:]}: ok')
    if failed:
        sys.exit('tests failed:\n  ' + '\n  '.join(failed))


def build_kind(repo, out, tc, bid, kind):
    """core, CADDRV and the modules of one kind: {file name: path}"""
    dest = out / ('modules' if kind == 'release' else 'debug/modules')
    run(['make', '-s', f'BUILD={kind}', f'BUILD_ID={bid}', f'TC={tc}'], cwd=repo)
    built = {'CORE.BIN': repo / 'build' / ('' if kind == 'release' else 'debug') / 'CORE.BIN'}
    for name in ('caddrv', 'cadbird', 'cadfind'):    # the last two go on no card by themselves: pack-card.py --bird
        ext = HERE / 'ext' / name
        run(['make', '-s', '-C', 'src/ext', f'EXT={name}', f'EXTDIR={ext}', f'BUILD={kind}',
             f'VERSION={(ext / "VERSION").read_text().strip()}', f'OUT={dest}', f'TC={tc}',
             *({'caddrv': [f'EXTRA={ext / "fwcad.ld"}'], 'cadfind': [f'EXTRA=-I{HERE / "ext/cadbird"}']}.get(name, []))], cwd=repo)
        built[f'{name.upper()}.OMX'] = dest / f'{name.upper()}.OMX'
    for (name,) in listed('MODULES'):
        mod = HERE / 'modules' / name      # native 0.3.0 modules: OMKit's own module rules, CADDRV's public header
        run(['make', '-s', '-C', 'src/modules', f'MOD={name}', f'MODDIR={mod}', f'BUILD={kind}',
             f'VERSION={(mod / "VERSION").read_text().strip()}', f'OUT={dest}', f'TC={tc}',
             f'EXTRA=-I{HERE / "ext/caddrv"} -I{HERE / "ext/cadfind"}'], cwd=repo)
        built[f'{name.upper()}.OMM'] = dest / f'{name.upper()}.OMM'
    for name, version in listed('UPSTREAM_MODULES'):
        run(['make', '-s', '-C', 'src/modules', f'MOD={name}', f'VERSION={version}', f'BUILD={kind}', 'RES_OVER=',
             f'OUT={dest}', f'TC={tc}'], cwd=repo)
        built[f'{name.upper()}.OMM'] = dest / f'{name.upper()}.OMM'
    return built


AS_CAMERA = {'stillsfx': 'camera'}           # cards made as the camera card, their INI after camera.ini's


def card(out, repo, ini, name, files):
    folder = out / f'card-{name}' / 'OMKIT'
    if folder.parent.exists():
        subprocess.run(['rm', '-rf', str(folder.parent)], check=True)
    (folder / 'MODULES').mkdir(parents=True)
    (folder / 'EXT').mkdir()
    (folder / 'CORE.BIN').write_bytes(files['CORE.BIN'].read_bytes())
    (folder / 'EXT' / 'CADDRV.OMX').write_bytes(files['CADDRV.OMX'].read_bytes())
    base = AS_CAMERA.get(ini.stem, ini.stem)
    camera = base in build020.CAMERA_CARDS
    text = ini.read_bytes()
    if base != ini.stem:
        ini = ini.with_name(base + '.ini')
        text = ini.read_bytes() + b'\n' + text
    wanted = build020.modules_on(ini) if camera else None
    for fname, path in files.items():
        if fname.endswith('.OMM') and (wanted is None or fname[:-4] in wanted):
            (folder / 'MODULES' / fname).write_bytes(path.read_bytes())
    (folder / 'OMKIT.INI').write_bytes(text)
    for rel, json_src in build020.CARD_FILES.get(ini.stem, {}).items():    # generated, never committed
        dest = folder / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        src = build020.films_json(json_src, out / f'films-{ini.stem}.json')
        run([sys.executable, ROOT / 'card/mklooks.py', src, dest], quiet=True)
    if re.search(rb'^\[optics\][^\[]*^effects\s*=\s*on', text, re.M | re.S):   # the phase `raw`: its programs
        run([sys.executable, repo / 'tools/dspset.py', 'copy', 'dsp', folder / 'DSP'], quiet=True)
    if camera and wanted and 'CADCOLOR' in wanted:
        run([sys.executable, repo / 'tools/grainset.py', 'copy', folder / 'GRAIN'], quiet=True)
        (folder / 'GRAIN' / 'README.TXT').write_text(
            'Film grain tiles from OMKit (github.com/necrostaz/omkit, resources/modules/filmlook/grain),\r\n'
            'licensed CC BY 4.0 (creativecommons.org/licenses/by/4.0). Unchanged. Studio uses them as\r\n'
            "its grain types; OMKit core reads every .GRN here at power-on.\r\n", newline='')
        run([sys.executable, repo / 'tools/presetset.py', 'copy', folder / 'FILMLOOK'], quiet=True)
        (folder / 'FILMLOOK' / 'README.TXT').write_text(     # D111: Studio's Film tab
            'Film presets from OMKit (github.com/necrostaz/omkit, resources/modules/filmlook/presets),\r\n'
            'licensed CC BY 4.0 (creativecommons.org/licenses/by/4.0). Unchanged. Studio lists every\r\n'
            '.ISP file here on its Film tab; add your own beside them. Film names describe a look and\r\n'
            'are trademarks of their owners, who have no part in this.\r\n', newline='')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('out', type=Path)
    ap.add_argument('--src', default=os.environ.get('OMKIT_SRC', UPSTREAM))
    ap.add_argument('--tc', default=os.environ.get('OMKIT_TC', str(Path.home() / 'opt/mn10300/bin/mn10300-elf-')))
    ap.add_argument('--test', action='store_true')
    a = ap.parse_args()
    if not Path(a.tc + 'gcc').exists():
        sys.exit(f'no MN10300 compiler {a.tc}gcc: run python3 tools/dev/mn10300.py ensure, or pass --tc')
    out = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    pin = (HERE / 'OMKIT_PIN').read_text().strip()
    repo = checkout(out, a.src, pin)
    if a.test:
        host_tests(repo, out, a.tc)
    bid = build_id(pin)
    release = build_kind(repo, out, a.tc, bid, 'release')
    debug = build_kind(repo, out, a.tc, bid, 'debug')
    for ini in sorted((HERE / 'cards').glob('*.ini')):
        card(out, repo, ini, ini.stem, release)
        if ini.stem in build020.CAMERA_CARDS:
            card(out, repo, ini, ini.stem + '-debug', debug)
    manifest = {'omkit_pin': pin, 'patches': [p.name for p in patches()], 'build_id': bid,
                'files': {**{k: {'sha256': sha256(v), 'size': v.stat().st_size} for k, v in release.items()},
                          **{'debug/' + k: {'sha256': sha256(v), 'size': v.stat().st_size} for k, v in debug.items()}}}
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    for name, f in manifest['files'].items():
        print(f'{f["sha256"][:16]}  {f["size"]:7d}  {name}')


if __name__ == '__main__':
    main()
