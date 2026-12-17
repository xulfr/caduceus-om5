#!/usr/bin/env python3
"""Build Caduceus on OMKit: OMKit at the pinned commit with this repository's patch queue, its core, every Caduceus
module in omkit/modules/, and one OM-Emu card folder per omkit/cards/*.ini. Nothing here builds firmware a camera can
install; the cards are for OM-Emu.

    python3 omkit/build.py OUT [--src URL_OR_DIR] [--tc PREFIX] [--test] [--check]

OUT/OMKit        the OMKit checkout: the pin, then omkit/patches/*.patch applied with git am (reset on every run)
OUT/modules      NAME.OMM for each module, and for OMKit's own modules named in omkit/UPSTREAM_MODULES
OUT/card-<name>  OMKIT/CORE.BIN, OMKIT/MODULES/*.OMM, OMKIT/OMKIT.INI from omkit/cards/<name>.ini
OUT/OMKit/build/debug/CORE.BIN  the debug core (OMK_DEBUG), for debug cards only (pack-card.py --debug-core)
OUT/manifest.json  pin, patches, SHA-256 and size of CORE.BIN, CORE-DEBUG.BIN and every module

--test   runs OMKit's host tests (make test-host) for the release and the debug kind, then each module's
         tests/test_*.c on the host, first; any failure stops the build
--check  compares the manifest's hashes with omkit/expected.json (written with --write-expected)
--tc     the MN10300 tool prefix (default ~/opt/mn10300/bin/mn10300-elf-, OMKit's toolchain/build-toolchain.sh)
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
UPSTREAM = 'https://github.com/necrostaz/omkit'
GIT_ID = ['-c', 'user.name=caduceus-omkit', '-c', 'user.email=caduceus-omkit@localhost']


def run(cmd, cwd=None, quiet=False):
    print('+', ' '.join(str(c) for c in cmd), flush=True)
    r = subprocess.run([str(c) for c in cmd], cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode or not quiet:
        sys.stdout.write(r.stdout)
    if r.returncode:
        sys.exit(f'failed ({r.returncode}): {" ".join(str(c) for c in cmd)}')
    return r.stdout


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def patches():
    return sorted((HERE / 'patches').glob('[0-9][0-9][0-9][0-9]-*.patch'))


def build_id(pin):
    """The core's build name, in its log's first line: caduceus-<last patch number>-<8 hex digits of SHA-256 over the pin and
    every patch>. Round 65 (owner): rounds 64 and 65 both printed "core 1.46 (caduceus)", so a log could not tell which core
    ran. Made from the inputs only - the same queue gives the same name and the same bytes (omkit/expected.json)"""
    h = hashlib.sha256(pin.encode())
    for patch in patches():
        h.update(patch.read_bytes())
    last = patches()[-1].name[:4] if patches() else '0000'
    return f'caduceus-{last}-{h.hexdigest()[:8]}'


def modules():
    return sorted(p for p in (HERE / 'modules').iterdir() if p.is_dir() and any(p.glob('*.c')))


def upstream_modules():
    """omkit/UPSTREAM_MODULES: OMKit's own modules built from the pinned tree with the queue: [(name, version)]"""
    lines = (HERE / 'UPSTREAM_MODULES').read_text().splitlines()
    return [tuple(line.split()[:2]) for line in lines if line.strip() and not line.startswith('#')]


def checkout(out, src, pin):
    """OUT/OMKit at the pin with the patch queue, from scratch each time (a failed git am leaves nothing behind)."""
    repo = out / 'OMKit'
    if not (repo / '.git').is_dir():
        run(['git', 'clone', '-q', src, repo])
    if subprocess.run(['git', 'cat-file', '-e', pin + '^{commit}'], cwd=repo, capture_output=True).returncode:
        run(['git', 'fetch', '-q', src, pin], cwd=repo)
    if (repo / '.git' / 'rebase-apply').exists():
        run(['git', 'am', '--abort'], cwd=repo)
    run(['git', 'checkout', '-q', '-f', '--detach', pin], cwd=repo)
    run(['git', 'clean', '-q', '-fdx', '-e', 'toolchain/'], cwd=repo)
    if patches():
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
        failed += [f'{kind}: {f}' for f in fails]
        if not oks:
            failed.append(f'{kind}: no test ran')
    failed += module_tests(repo, out)
    if failed:
        sys.exit('host tests failed:\n  ' + '\n  '.join(failed))


def module_tests(repo, out):
    """omkit/modules/<name>/tests/test_*.c: host programs against the pinned SDK headers; each prints "ok" """
    failed = []
    for test in sorted((HERE / 'modules').glob('*/tests/test_*.c')):
        exe = out / 'module-tests' / f'{test.parent.parent.name}-{test.stem}'
        exe.parent.mkdir(parents=True, exist_ok=True)
        run([os.environ.get('HOST_CC', 'gcc'), '-std=c99', '-O1', '-Wall', '-Wextra', '-Werror',
             '-I', repo / 'src/sdk/include', '-I', test.parent.parent, test, '-o', exe], quiet=True)
        r = subprocess.run([str(exe)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        name = f'{test.parent.parent.name}: {test.stem[5:]}'
        if r.returncode or r.stdout.strip() != 'ok':
            failed.append(f'module {name}: ' + r.stdout.strip().replace('\n', '; '))
        else:
            print(f'module test {name}: ok')
    return failed


# Files a card folder gets besides core, the modules and its INI: OMKIT-relative path -> the films JSON mklooks.py reads
# ('starter': the legacy release's set, card/starter.json's films from looklab/films.json, as tools/mkrelease.py makes it)
CARD_FILES = {'studio': {'CADCOLOR/STUDIO.BIN': 'tools/dev/films-test.json'},
              'studio-off': {'CADCOLOR/STUDIO.BIN': 'tools/dev/films-test.json'},
              'studio-pmto': {'CADCOLOR/STUDIO.BIN': 'tools/dev/films-test.json'},
              'camera': {'CADCOLOR/LOOKS.BIN': 'starter'}}
# Cards for a camera: only the modules their INI turns on are copied (test modules such as CADKEYT never go on one)
CAMERA_CARDS = {'camera'}


def films_json(src, tmp):
    if src != 'starter':
        return ROOT / src
    films = {f['name']: f for f in json.loads((ROOT / 'looklab/films.json').read_text(encoding='utf-8'))['films']}
    tmp.write_text(json.dumps([films[n] for n in json.loads((ROOT / 'card/starter.json').read_text(encoding='utf-8'))]))
    return tmp


def modules_on(ini):
    on, section = set(), ''
    for line in ini.read_text().splitlines():
        line = line.split(';')[0].strip()
        if line.startswith('['):
            section = line.strip('[]').lower()
        elif section == 'modules' and '=' in line:
            k, v = (x.strip() for x in line.split('=', 1))
            if v.lower() == 'on':
                on.add(k.upper())
    return on


def build(repo, out, tc, bid):
    run(['make', '-s', 'BUILD=release', f'BUILD_ID={bid}', f'TC={tc}'], cwd=repo)
    built = {}
    for mod in modules():
        version = (mod / 'VERSION').read_text().strip() if (mod / 'VERSION').exists() else '0.1'
        run(['make', '-s', '-C', 'src/modules', f'MOD={mod.name}', f'MODDIR={mod}', f'VERSION={version}',
             f'OUT={out / "modules"}', f'TC={tc}'], cwd=repo)
        built[mod.name.upper()] = out / 'modules' / f'{mod.name.upper()}.OMM'
    for name, version in upstream_modules():
        run(['make', '-s', '-C', 'src/modules', f'MOD={name}', f'VERSION={version}', 'BUILD=release', 'RES_OVER=',
             f'OUT={out / "modules"}', f'TC={tc}'], cwd=repo)
        built[name.upper()] = out / 'modules' / f'{name.upper()}.OMM'
    core = repo / 'build' / 'CORE.BIN'
    # The debug core for debug cards (tools/profile-studio/pack-card.py --debug-core): the same sources with OMK_DEBUG,
    # in the manifest as CORE-DEBUG.BIN; never in a card folder here
    run(['make', '-s', 'BUILD=debug', f'BUILD_ID={bid}', f'TC={tc}'], cwd=repo)
    for ini in sorted((HERE / 'cards').glob('*.ini')):
        card = out / f'card-{ini.stem}' / 'OMKIT'
        if card.parent.exists():
            subprocess.run(['rm', '-rf', str(card.parent)], check=True)
        (card / 'MODULES').mkdir(parents=True)
        (card / 'CORE.BIN').write_bytes(core.read_bytes())
        wanted = modules_on(ini) if ini.stem in CAMERA_CARDS else set(built)
        for name, omm in built.items():
            if name in wanted:
                (card / 'MODULES' / omm.name).write_bytes(omm.read_bytes())
        (card / 'OMKIT.INI').write_bytes(ini.read_bytes())
        for rel, json_src in CARD_FILES.get(ini.stem, {}).items():    # generated, never committed
            dest = card / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            src = films_json(json_src, out / f'films-{ini.stem}.json')
            run([sys.executable, ROOT / 'card/mklooks.py', src, dest], quiet=True)
        if ini.stem in CAMERA_CARDS and 'CADCOLOR' in wanted:
            # Round 21: OMKit's grain tiles (CC BY 4.0) for Studio's grain types; grainset checks them as core does
            run([sys.executable, repo / 'tools/grainset.py', 'copy', card / 'GRAIN'], quiet=True)
            (card / 'GRAIN' / 'README.TXT').write_text(
                'Film grain tiles from OMKit (github.com/necrostaz/omkit, resources/modules/filmlook/grain),\r\n'
                'licensed CC BY 4.0 (creativecommons.org/licenses/by/4.0). Unchanged. Studio uses them as\r\n'
                "its grain types; OMKit core reads every .GRN here at power-on.\r\n", newline='')
    return core, built


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('out', type=Path)
    ap.add_argument('--src', default=os.environ.get('OMKIT_SRC', UPSTREAM))
    ap.add_argument('--tc', default=os.environ.get('OMKIT_TC', str(Path.home() / 'opt/mn10300/bin/mn10300-elf-')))
    ap.add_argument('--test', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--write-expected', action='store_true')
    a = ap.parse_args()
    if not Path(a.tc + 'gcc').exists():
        sys.exit(f'no MN10300 compiler {a.tc}gcc: build it with OMKit toolchain/build-toolchain.sh or pass --tc')
    out = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    pin = (HERE / 'OMKIT_PIN').read_text().strip()
    repo = checkout(out, a.src, pin)
    if a.test:
        host_tests(repo, out, a.tc)
    core, built = build(repo, out, a.tc, build_id(pin))
    debug_core = repo / 'build' / 'debug' / 'CORE.BIN'
    manifest = {
        'omkit_pin': pin,
        'patches': [p.name for p in patches()],
        'build_id': build_id(pin),
        'files': {'CORE.BIN': {'sha256': sha256(core), 'size': core.stat().st_size},
                  'CORE-DEBUG.BIN': {'sha256': sha256(debug_core), 'size': debug_core.stat().st_size},
                  **{p.name: {'sha256': sha256(p), 'size': p.stat().st_size} for p in built.values()}},
    }
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    for name, f in manifest['files'].items():
        print(f'{f["sha256"]}  {f["size"]:7d}  {name}')
    expected_path = HERE / 'expected.json'
    if a.write_expected:
        expected_path.write_text(json.dumps(manifest, indent=2) + '\n')
        print(f'wrote {expected_path}')
    if a.check:
        expected = json.loads(expected_path.read_text())
        if expected != manifest:
            sys.exit(f'build differs from {expected_path}: rebuild with --write-expected if the change is intended')
        print('build matches omkit/expected.json')


if __name__ == '__main__':
    main()
