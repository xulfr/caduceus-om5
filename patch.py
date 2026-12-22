#!/usr/bin/env python3
"""Caduceus for OM-5: make the SD-card update file from OM's official firmware.

    python3 patch.py                 newest release for the OM-5 Mark II (not a -dev candidate); downloads OM's firmware 1.1 if it is not here
    python3 patch.py --stock FILE    use this copy of OLY_E_148_1100_0000_0000.BIN
    python3 patch.py --release NAME  another release from releases/
    python3 patch.py --out DIR       where to write (default: ./card)

Writes  DIR/DCOLYMP/E1489999.BIN       the patched update (copy the DCOLYMP folder to the top of the SD card)
        DIR/restore/DCOLYMP/E1489999.BIN  OM's own firmware 1.1, to go back
        DIR/OM5MOD/LOOKS.BIN            the starter films, when the release has them
        DIR/OM5MOD/CADUCEUS.BIN         the card file (Caduceus's code and hooks), when the release has one
        DIR/OM5MOD/GPU.TXT              the GPU drawings' switch, when the release sets it
A release on OMKit (v0.3.0 on) writes DIR/OMKIT (the card folder) and, for the loader, DIR/DCOLYMP/E1489999.BIN
(OMKit's loader patch on OM's firmware, made by OMKit's firmware tool) and DIR/restore; --card-only writes no
firmware file, for a camera that already has the loader.

A card-only release (a new card file for a base already released) writes only OM5MOD: the camera keeps the base it
has. The card file is checked on its own: its SHA-256, format, CRC-32, base id, body bounds, and the bytes every
table entry expects against the base made from your stock file.

Needs only Python 3.8+ (3.9+ for a release on OMKit). It never talks to a camera. It contains no OM firmware: it works on the official file,
checks that file's SHA-256, applies this project's changes and checks the result against the release's SHA-256.
"""
import argparse, json, os, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'tools'))
from oly_container import parse, reconstruct, replace_payload, sha256   # noqa: E402
from oly_compress import expand_image, repack_image                      # noqa: E402
from oly_resource import alias_images                                    # noqa: E402

UNTESTED = """
  ************************************************************************
  EXPERIMENTAL CAMERA FIRMWARE.

  Four OM-5 Mark II builds of this work left the owner's camera in a
  boot loop (November 2026). Each time OM's own firmware could be
  put back from the card, but nothing shows that this will always work.
  A camera that cannot start may need OM service, at your cost.

  Read docs/SAFETY.md first. If you still want the file, type  UNTESTED
  ************************************************************************
"""


class Refuse(Exception):
    pass


def fetch_stock(rel):
    """Ask OM's update server for the firmware, as OM Workspace does (request adapted from Caduceus,
    cakelesscoder/caduceus-ep7, Apache-2.0)."""
    import urllib.request, xml.etree.ElementTree as ET
    code, want = rel['model_code'], rel['stock']['file']
    t = time.strftime('%Y%m%d%H%M%S', time.gmtime())
    req = ("<?xml version='1.0' encoding='utf-8'?><firmware_demand><revision>0001</revision>"
           "<mac_address>00-00-00-00-00-00</mac_address><time>" + t + "</time><language>ENU</language>"
           "<application>FWUT</application><type>0000</type><version>00005000</version><os>WIN</os>"
           "<country_code>0001</country_code><hardwares><firmup_mode>0</firmup_mode><hardware_info>"
           f"<hard_code>OLY{code}000000000</hard_code><firmware_version>00001000</firmware_version>"
           "<serial_no>000000000</serial_no></hardware_info></hardwares></firmware_demand>")
    hdrs = {'User-Agent': 'Olympus', 'Content-Type': 'text/xml; Charset=UTF-8'}
    print(f'Asking OM Digital Solutions for the {rel["model"]} firmware ...')
    try:
        with urllib.request.urlopen(urllib.request.Request('https://fw01.om-digitalsolutions.net/ww_inform/fcache.do',
                                                           req.encode(), hdrs), timeout=60) as r:
            info = ET.fromstring(r.read()).find('.//firmware_info')
        name = info.findtext('file_name') if info is not None else None
        if name != want:
            raise Refuse(f'OM offers {name!r}, not {want} (a newer firmware, which this release does not support). '
                         f'Get {want} another way and use --stock FILE.')
        url = info.findtext('url')
        print(f'Downloading {want} from {url.split("/")[2]}')
        buf, size = bytearray(), rel['stock']['bytes']
        with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'Olympus'}), timeout=120) as r:
            while True:
                chunk = r.read(1 << 20)
                if not chunk:
                    break
                buf += chunk
                print(f'\r  {len(buf) >> 20} / {size >> 20} MiB', end='', flush=True)
        print()
        return bytes(buf)
    except (OSError, ET.ParseError) as e:
        raise Refuse(f'the download did not work ({e}). Get {want} another way and use --stock FILE.')


def find_stock(name):
    for d in (HERE, Path.cwd(), Path.home() / 'Downloads'):
        if (d / name).is_file():
            return d / name
    return None


def newest():
    def key(p):
        import re
        return [int(x) if x.isdigit() else x for x in re.split(r'(\d+)', p.name)]
    # development candidates (v0.3.0-dev1 ...) are only made with --release NAME: the default stays the newest
    # release proper, the last the owner reported working (tests/test_release.py)
    rels = sorted((p for p in (HERE / 'releases').iterdir() if (p / 'patch.json').is_file() and '-dev' not in p.name),
                  key=key)
    if not rels:
        raise Refuse('no release in releases/')
    return rels[-1].name


def base_main(rel, stock):
    """The expanded main program of the release's base: stock with its edits, checked."""
    if sha256(stock) != rel['stock']['sha256']:
        raise Refuse(f'this is not {rel["stock"]["file"]} as OM publishes it (SHA-256 differs); nothing was written')
    blocks = parse(stock)
    by_kind = {b.kind: b for b in blocks}
    main = bytearray(expand_image(by_kind[0x100].payload))
    m = rel['main']
    if sha256(main) != m['expanded_before_sha256']:
        raise Refuse('the main program does not expand to the expected bytes')
    base = int(m['cpu_base'], 16)
    for e in m['edits']:
        at, new = int(e['address'], 16) - base, bytes.fromhex(e['bytes'])
        if sha256(main[at:at + len(new)]) != e['before_sha256']:
            raise Refuse(f'unexpected bytes at {e["address"]}')
        main[at:at + len(new)] = new
    if sha256(main) != m['expanded_after_sha256']:
        raise Refuse('the patched main program differs from the release')
    return blocks, by_kind, bytes(main)


CARD_MAGIC, CARD_FORMAT, CARD_BUF, CARD_MAX, IMG_LO, IMG_HI = 0x42444143, 2, 0x63600000, 0x80000, 0x60021020, 0x617e1020
CARD_HOOKS = 512                    # firmware/om5ii/loader.s LD_SITES


def check_card(data, rel, base, main):
    """A format-2 card file (firmware/om5ii/loader.s reads it) against the release and its base: the checks the loader
    makes, before it is copied to a card. base: the base release's patch.json; main: that base's expanded main."""
    import struct, zlib
    block = rel['card_block']
    if sha256(data) != block['sha256']:
        raise Refuse('the release\'s CADUCEUS.BIN differs from its patch.json; nothing more was written')
    if len(data) < 64 or len(data) > CARD_MAX:
        raise Refuse('CADUCEUS.BIN: its size is outside 64 bytes .. 512 KiB')
    magic, fmt, base_id, hlen, blen, crc, body, init, start, count = struct.unpack_from('<10I', data)
    if magic != CARD_MAGIC or fmt != CARD_FORMAT:
        raise Refuse('CADUCEUS.BIN is not a card file of format 2')
    if f'{base_id:#010x}' != rel['base_id'] or rel['base_id'] != base.get('base_id'):
        raise Refuse(f'CADUCEUS.BIN is for base {base_id:#010x}, not this release\'s base {base.get("base_id")}')
    if hlen % 64 or not 64 <= hlen <= len(data) or blen != len(data) - hlen or body != CARD_BUF + hlen:
        raise Refuse('CADUCEUS.BIN: header, body length or body address out of bounds')
    if not (body <= init < body + blen and body <= start < body + blen):
        raise Refuse('CADUCEUS.BIN: an entry point outside its body')
    if crc != zlib.crc32(data[24:]):
        raise Refuse('CADUCEUS.BIN: CRC-32 differs')
    edits = [(int(e['address'], 16), int(e['address'], 16) + len(e['bytes']) // 2) for e in base['main']['edits']]
    at = 64
    hooks = 0
    for _ in range(count):
        if at + 8 > hlen:
            raise Refuse('CADUCEUS.BIN: the patch table runs past its header')
        address, length, kind, _flags = struct.unpack_from('<IHBB', data, at)
        end = address + length
        if not 1 <= length <= 255 or kind > 1 or not IMG_LO <= address < end <= IMG_HI or at + 8 + 2 * length > hlen:
            raise Refuse(f'CADUCEUS.BIN: table entry at {address:#x} out of bounds')
        if kind == 1 and address // 16 != (end - 1) // 16:
            raise Refuse(f'CADUCEUS.BIN: hook at {address:#x} crosses a 16-byte line')
        hooks += kind == 1
        if hooks > CARD_HOOKS:
            raise Refuse(f'CADUCEUS.BIN: more than {CARD_HOOKS} hooks (the loader keeps at most that many sites)')
        if address < 0x60cbe800 < end:
            raise Refuse(f'CADUCEUS.BIN: table entry at {address:#x} crosses the end of the protected range')
        if any(address < hi and lo < end for lo, hi in edits):
            raise Refuse(f'CADUCEUS.BIN: table entry at {address:#x} overlaps the base\'s own edits')
        if data[at + 8:at + 8 + length] != main[address - IMG_LO:end - IMG_LO]:
            raise Refuse(f'CADUCEUS.BIN: the bytes it expects at {address:#x} are not the base\'s')
        at = (at + 8 + 2 * length + 3) & ~3
    return count


def build(rel, stock):
    blocks, by_kind, main = base_main(rel, stock)
    m = rel['main']
    print('Packing the main program (about a quarter of a minute) ...')
    stored = repack_image(by_kind[0x100].payload, bytes(main), split=True, literal_limit=0,
                          stream_length=m.get('stream_length'))
    if sha256(stored) != m['stored_after_sha256']:
        raise Refuse('the packed main program differs from the release')
    res = alias_images(by_kind[0x101].payload, [(int(a, 16), int(b, 16)) for a, b in rel['resource']['aliases']],
                       rel['resource'].get('lz4_recipe'), rel['resource'].get('artwork'))
    if sha256(res) != rel['resource']['after_sha256']:
        raise Refuse('the resource block differs from the release')
    new = {0x100: stored, 0x101: res}
    image = reconstruct([replace_payload(b, new[b.kind]) if b.kind in new else b for b in blocks])
    if len(image) != rel['package']['bytes'] or sha256(image) != rel['package']['sha256']:
        raise Refuse('the update file differs from the release; nothing was written')
    parse(image)                                    # every component checksum once more
    return image


def make_omkit(folder, rel, stock_path, out, card_only):
    """A release on OMKit: the card (card.zip) and, unless card_only, OMKit's loader update made from OM's official
    firmware by OMKit's own firmware tool (loader/). Everything is made and checked before anything is written."""
    import importlib.util, zipfile
    data = (folder / 'card.zip').read_bytes()
    if sha256(data) != rel['card']['sha256']:
        raise Refuse('the release\'s card.zip differs from its patch.json; nothing was written')
    import io
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        files = {n: z.read(n) for n in z.namelist()}
    stock = image = None
    if not card_only:
        spec = importlib.util.spec_from_file_location('omkit_firmware', folder / 'loader/omkit_firmware.py')
        tool = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(tool)
        path = stock_path or find_stock(rel['stock']['file'])
        stock = path.read_bytes() if path else fetch_stock(rel)
        if sha256(stock) != rel['stock']['sha256']:
            raise Refuse(f'this is not {rel["stock"]["file"]} as OM publishes it (SHA-256 differs); nothing was written')
        with tempfile.TemporaryDirectory() as d:
            source = Path(d) / rel['stock']['file']
            source.write_bytes(stock)
            try:
                tool.run(folder / 'loader', Path(d) / 'output', str(source))
            except Exception as e:
                raise Refuse(f'OMKit\'s firmware tool stopped: {e}; nothing was written')
            image = (Path(d) / 'output/patched/DCOLYMP/E1489999.BIN').read_bytes()
        if sha256(image) != rel['loader']['patched_sha256']:
            raise Refuse('the update file differs from the release; nothing was written')
    # Recovery first, the update file last. A looks file already there is the user's: kept.
    if image:
        atomic_write(out / 'restore/DCOLYMP/E1489999.BIN', stock)
    for name, content in sorted(files.items()):
        if name == 'OMKIT/CADCOLOR/LOOKS.BIN' and (out / name).exists():
            continue
        atomic_write(out / name, content)
    if image:
        atomic_write(out / 'DCOLYMP/E1489999.BIN', image)
    print(f'\nDone. In {out}:')
    print('  OMKIT/                        the card folder: copy it to the top of the SD card')
    if image:
        print('  DCOLYMP/E1489999.BIN          OMKit\'s loader update, flashed once, SHA-256 ' + sha256(image))
        print('  restore/DCOLYMP/E1489999.BIN  OM\'s firmware 1.1, to go back')
        print('Already running OMKit (and no OM firmware installed since)? Copy only OMKIT: the loader stays.')
    print('Next: docs/INSTALL-OMKIT.md')


def atomic_write(path, data):
    """Publish a complete file; a failed write must not truncate an existing update."""
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, prefix='.' + path.name + '.',
                                         suffix='.tmp', delete=False) as f:
            temporary = Path(f.name)
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.replace(temporary, path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--stock', type=Path)
    ap.add_argument('--release')
    ap.add_argument('--out', type=Path, default=Path.cwd() / 'card')
    ap.add_argument('--card-only', action='store_true',
                    help='OMKit releases: only the card folder, for a camera that already has OMKit\'s loader')
    ap.add_argument('--i-accept-untested', action='store_true', help=argparse.SUPPRESS)
    a = ap.parse_args()
    try:
        name = a.release or newest()
        folder = HERE / 'releases' / name
        if not (folder / 'patch.json').is_file():
            raise Refuse(f'no release {name}')
        rel = json.loads((folder / 'patch.json').read_text())
        print(f'Caduceus for OM-5, release {name}: {rel["model"]}, firmware {rel["firmware"]}')
        base = rel
        if rel.get('card_only'):
            # a new card file for a base already released: that release must be here, with the same base
            known = HERE / 'releases' / rel['base']['release'] / 'patch.json'
            base = json.loads(known.read_text()) if known.is_file() else None
            if (not base or 'main' not in base or base.get('base_id') != rel['base_id']
                    or base['package']['sha256'] != rel['base']['package_sha256']):
                raise Refuse(f'its base {rel["base"]["release"]} ({rel["base_id"]}) is not in releases/; nothing was written')
            print(f'A card-only release: it needs the base {rel["base"]["release"]} on the camera (base id {rel["base_id"]})')
        if rel.get('blocked'):
            raise Refuse(rel['blocked'] + ' Do not flash it. See docs/SAFETY.md; nothing was written')
        if not rel.get('camera_tested') and not a.i_accept_untested:
            print(UNTESTED)
            if input('> ').strip() != 'UNTESTED':
                raise Refuse('stopped; nothing was written')
        if rel.get('kind') == 'omkit':
            make_omkit(folder, rel, a.stock, a.out, a.card_only)
            return
        if a.card_only:
            raise Refuse(f'--card-only is for OMKit releases, not {name}')
        path = a.stock or find_stock(base['stock']['file'])
        stock = path.read_bytes() if path else fetch_stock(base)
        image = None if rel.get('card_only') else build(rel, stock)
        block = rel.get('card_block')
        card = (folder / 'CADUCEUS.BIN').read_bytes() if block else None
        if block and block.get('format') == 2:
            check_card(card, rel, base, base_main(base, stock)[2])
        elif block and sha256(card) != block['sha256']:
            raise Refuse('the release\'s CADUCEUS.BIN differs from its patch.json; nothing was written')
        out = a.out
        # Publish recovery first and the install last. Never replace a user's looks.
        if image:
            atomic_write(out / 'restore/DCOLYMP/E1489999.BIN', stock)
        looks = out / 'OM5MOD/LOOKS.BIN'
        kept_looks = looks.exists()
        if not kept_looks and (folder / 'LOOKS.BIN').is_file():
            atomic_write(looks, (folder / 'LOOKS.BIN').read_bytes())
        if block:
            # The card file: made for exactly this base, so always the release's own (never kept)
            atomic_write(out / block['file'], card)
        switch = rel.get('gpu_switch')
        if switch:
            # The GPU drawings' switch (one character: '2' the GPU drawings alone, '1' diagnostic)
            if switch.get('file') != 'OM5MOD/GPU.TXT' or switch.get('text') not in ('1', '2'):
                raise Refuse('the release\'s gpu_switch is not OM5MOD/GPU.TXT with 1 or 2; nothing more was written')
            atomic_write(out / switch['file'], switch['text'].encode('ascii'))
        if image:
            atomic_write(out / 'DCOLYMP/E1489999.BIN', image)
        print(f'\nDone. In {out}:')
        if image:
            print('  DCOLYMP/E1489999.BIN          the patched update, SHA-256 ' + sha256(image))
            print('  restore/DCOLYMP/E1489999.BIN  OM\'s firmware 1.1, to go back')
        else:
            print(f'  (no update file: keep the base {rel["base"]["release"]} you flashed)')
        if block:
            print('  OM5MOD/CADUCEUS.BIN           ' + ('the card file, made for this base' if block.get('format') == 2
                                                      else 'the Picture Mode graphics, made for this update'))
        if switch:
            print('  OM5MOD/GPU.TXT                the GPU drawings\' switch (' + switch['text'] + ')')
        if (out / 'OM5MOD' / 'LOOKS.BIN').is_file():
            print('  OM5MOD/LOOKS.BIN              ' + ('your existing looks (kept)' if kept_looks else 'the starter looks'))
        if block and block.get('format') == 2:
            if image:
                print('After the update has run, delete DCOLYMP/E1489999.BIN from the card: Caduceus stays off (stock)')
                print('while OM\'s update file is on the card.')
            print('Without the card, or without OM5MOD/CADUCEUS.BIN, the camera runs stock plus the base.')
        print('Next: docs/INSTALL.md')
    except Refuse as e:
        print(f'\nStopped: {e}')
        sys.exit(1)
    except (EOFError, KeyboardInterrupt):
        print('\nStopped; preparation may be incomplete. Run again before copying files.')
        sys.exit(1)
    except OSError as e:
        print(f'\nStopped: {e}. Preparation is incomplete; run again before copying files.')
        sys.exit(1)


if __name__ == '__main__':
    main()
