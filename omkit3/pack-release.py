#!/usr/bin/env python3
"""Make a release's card.zip from a camera-trial ZIP (omkit3/pack-card.py): the program files byte for byte, so what
is released is what was tried; only OMKIT.INI's settings differ, and the trial note is replaced by the licences.

    python3 omkit3/pack-release.py TRIAL.zip releases/NAME/card.zip --omkit OMKIT_CHECKOUT

OMKIT.INI: the trial's settings without its comments, `[CADCOLOR] trace` left out and `[core] power_rescue = off` (the
rescue of a frozen camera with the lever off is a diagnostic of the debug core; its rule in these builds does not allow
for charging, PC mode or a long exposure's noise reduction, OMKit #23). patch.py writes the ZIP's contents to a card."""
import argparse
from hashlib import sha256
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parent.parent
HEADER = ('; Caduceus for OM-5 Mark II on OMKit. Settings: docs/INSTALL-OMKIT.md in the Caduceus repository.\n'
          '; The log is OMKIT\\LOG\\CORE.LOG: send it with a report.\n\n')


def release_ini(text):
    lines = [l for l in text.replace('\r\n', '\n').split('\n') if l.strip() and not l.lstrip().startswith(';')]
    out = []
    for line in lines:
        if line.split('=')[0].strip() == 'trace':
            continue
        if line.startswith('[') and out:
            out.append('')
        out.append(line)
        if line == '[core]':
            out.append('power_rescue = off')
    if out.count('power_rescue = off') != 1:
        raise SystemExit('OMKIT.INI has no [core] section')
    return (HEADER + '\n'.join(out) + '\n').replace('\n', '\r\n').encode('ascii')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('trial', type=Path)
    ap.add_argument('output', type=Path)
    ap.add_argument('--omkit', type=Path, required=True, help='an OMKit checkout, for its licence and notice')
    a = ap.parse_args()
    with ZipFile(a.trial) as z:
        files = {n: z.read(n) for n in z.namelist() if n.startswith('OMKIT/')}
    files['OMKIT/OMKIT.INI'] = release_ini(files['OMKIT/OMKIT.INI'].decode('ascii'))
    for name, path in (('Caduceus-LICENSE.txt', ROOT / 'LICENSE'), ('Caduceus-NOTICE.txt', ROOT / 'NOTICE'),
                       ('OMKit-NOTICE.txt', a.omkit / 'NOTICE'),
                       ('OMKit-LICENSE-CC-BY-4.0.txt', a.omkit / 'LICENSE-CC-BY-4.0')):
        files['LICENSES/' + name] = path.read_bytes()
    files['SHA256SUMS.txt'] = ''.join(f'{sha256(d).hexdigest()}  {n}\n' for n, d in sorted(files.items())).encode()
    with ZipFile(a.output, 'w') as z:
        for name, data in sorted(files.items()):
            info = ZipInfo(name, (2026, 12, 22, 0, 0, 0))       # fixed, so the same input gives the same ZIP
            info.compress_type = ZIP_DEFLATED
            z.writestr(info, data)
    print(f'{a.output}: {len(files)} files, {a.output.stat().st_size} bytes, SHA-256 {sha256(a.output.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
