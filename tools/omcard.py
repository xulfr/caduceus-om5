"""Readers and writers for the files Caduceus puts on an SD card, shared by tools/migrate_legacy_card.py and
tools/return_to_stock.py. Host side only: nothing here talks to a camera.

Formats (each mirrors the camera-side reader named beside it; a change there needs the same change here):
- OM5F version 1 looks (LOOKS.BIN, STUDIO.BIN): docs/FORMATS.md; omkit/modules/cadcolor/looks.c looks_parse.
- The recipe archive "CADR" version 2 (STUDY2A/B.DAT, MONO2A/B.DAT): omkit/modules/cadcolor/recfile.h,
  studioarchive.c, mono.c; tools/profile-studio/camera-copies.mjs.
- OMKit's module stores "OMKS" version 1 (OMKIT/STORE/NAME.STA|.STB): OMKit's src/core/store.c (pinned upstream,
  omkit/OMKIT_PIN).
- The white balance record of CADWB: omkit/modules/cadwb/wbrec.c.
"""
from dataclasses import dataclass, field
import hashlib
from pathlib import Path, PurePosixPath
import struct
import zipfile
import zlib

# ---------------------------------------------------------------- the card as a set of files

class Card:
    """A card's files by path (posix, as stored). Lookups ignore case, as the camera's FAT file system does."""

    def __init__(self, files, source):
        self.files = dict(files)
        self.source = source
        self._fold = {}
        for name in self.files:
            self._fold.setdefault(name.upper(), name)

    @classmethod
    def load(cls, path):
        path = Path(path)
        if path.is_dir():
            files = {p.relative_to(path).as_posix(): p.read_bytes() for p in sorted(path.rglob('*')) if p.is_file()}
            return cls(files, str(path))
        if zipfile.is_zipfile(path):
            files = {}
            with zipfile.ZipFile(path) as z:
                for info in z.infolist():
                    if info.is_dir():
                        continue
                    name = PurePosixPath(info.filename.replace('\\', '/'))
                    if name.is_absolute() or '..' in name.parts:
                        raise ValueError(f'{path}: unsafe path in the ZIP: {info.filename}')
                    files[name.as_posix()] = z.read(info)
            return cls(files, str(path))
        raise ValueError(f'{path}: neither a folder nor a ZIP file')

    def name(self, path):
        """The stored spelling of path, or None."""
        return self._fold.get(path.upper())

    def get(self, path):
        stored = self.name(path)
        return None if stored is None else self.files[stored]

    def under(self, folder):
        """Stored paths inside folder (any depth)."""
        prefix = folder.rstrip('/').upper() + '/'
        return sorted(n for n in self.files if n.upper().startswith(prefix))


def crc32(data):
    return zlib.crc32(data) & 0xffffffff


def sha256(data):
    return hashlib.sha256(data).hexdigest()

# ---------------------------------------------------------------- firmware update files

# OM's own update files (tools/fetch_stock.py STOCK; tests check the two agree)
STOCK_FIRMWARE = {
    '9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637': 'OM-5 Mark II (E148) firmware 1.1',
    'a0c91f3ac7caaf0925b2af609e711183cf3b5982b3333224bcef26c0c5943d11': 'OM-5 (E144) firmware 1.2',
}


def firmware_kind(name, data):
    """'stock: <what>' for OM's own update file, 'update' for any other OM update container (a patched build, another
    model or version), None for a file that is not one. An update container starts with 'OE' (tools/oly_container.py);
    the camera installs only DCOLYMP/E<model>9999.BIN, but any copy is a firmware image."""
    what = STOCK_FIRMWARE.get(sha256(data))
    if what:
        return 'stock: ' + what
    upper = name.upper()
    looks_named = upper.endswith('.BIN') and (upper.startswith('DCOLYMP/') or PurePosixPath(upper).name.startswith(
        ('OLY_E_', 'E1')))
    if data[:2] == b'OE' and len(data) >= 64:
        address, length = struct.unpack_from('<II', data, 8)
        if length and length % 16 == 0 and 64 + length <= len(data):
            return 'update'
    if looks_named and len(data) > 1 << 20:
        return 'update'
    return None

# ---------------------------------------------------------------- OM5F looks

LOOK_MAX, LOOK_NAME = 10, 12
OM5F_MAX = 32 + 80 * LOOK_MAX


@dataclass
class Look:
    hue: list
    light: list
    sat: list
    wb_on: int
    wb_ab: int
    wb_gm: int
    contrast: int
    sharpness: int
    shading: int
    shadows: int
    midtones: int
    highlights: int
    name: str

    def values(self):
        """The 45 value bytes of look_t (looks.h), in order."""
        return [*self.hue, *self.light, *self.sat, self.wb_on, self.wb_ab, self.wb_gm, self.contrast,
                self.sharpness, self.shading, self.shadows, self.midtones, self.highlights]


def _name_ok(raw):
    """The name rule of looks.c / studioarchive.c: 1..12 printable ASCII bytes without '@', then zeros."""
    end = raw.find(0)
    end = len(raw) if end < 0 else end
    if end < 1 or end > LOOK_NAME or any(c < 32 or c > 126 or c == 64 for c in raw[:end]):
        return None
    if any(raw[end:]):
        return None
    return raw[:end].decode('ascii')


def parse_om5f(data):
    """The looks of an OM5F version 1 file, or raise ValueError with the reason (the camera ignores such a file)."""
    n = len(data)
    if n < 112 or n > OM5F_MAX or data[:4] != b'OM5F':
        raise ValueError('not an OM5F file (length or magic)')
    total, crc, version, count = struct.unpack_from('<IIHH', data, 4)
    if total != n or version != 1 or not 1 <= count <= LOOK_MAX or n != 32 + 80 * count:
        raise ValueError('OM5F header: length, version or count')
    if crc != crc32(data[12:]):
        raise ValueError('OM5F checksum')
    looks = []
    for i in range(count):
        r = data[32 + 80 * i:32 + 80 * (i + 1)]
        s = struct.unpack_from('64b', r)
        bad = (any(not -7 <= v <= 7 for v in s[0:24]) or any(not -5 <= v <= 5 for v in s[24:36])
               or s[36] not in (0, 1) or not -7 <= s[37] <= 7 or not -7 <= s[38] <= 7
               or not -2 <= s[41] <= 2 or not -2 <= s[42] <= 2 or not -5 <= s[43] <= 5
               or any(not -7 <= v <= 7 for v in s[44:47]))
        name = _name_ok(r[64:64 + LOOK_NAME])
        if bad or name is None:
            raise ValueError(f'OM5F look {i + 1}: a value out of range or a bad name')
        looks.append(Look(list(s[0:12]), list(s[12:24]), list(s[24:36]), s[36], s[37], s[38], s[41], s[42], s[43],
                          s[44], s[45], s[46], name))
    return looks

# ---------------------------------------------------------------- the recipe archive (CADR version 2)

REC_COLOUR, REC_MONO, REC_FAV = 1, 2, 1
COPIES_MAX = 100                            # STUDIO_COPIES, MONO_COPIES
COLOUR_PAYLOAD, MONO_PAYLOAD = 98, 23
EV_COUNT = 40
# editui.c lo / hi: Hue 12, Lightness 12, Color Mix 6, tints (colour, strength) x 3, balance, blacks, whites, sharpness
EV_LO = [-7] * 30 + [0] * 6 + [-5, -7, -7, -5]
EV_HI = [7] * 30 + [11, 10, 11, 10, 11, 10] + [5, 7, 7, 2]
# Mono record (camera-copies.mjs): filter, filter level, toning, film grain, contrast, sharpness, shading, H, M, S
MONO_KEYS = ('filter', 'filter level', 'toning', 'film grain', 'contrast', 'sharpness', 'shading', 'highlights',
             'midtones', 'shadows')
MONO_LO = (0, 0, 0, 0, -2, -2, -5, -7, -7, -7)
MONO_HI = (8, 3, 4, 3, 2, 2, 5, 7, 7, 7)
SEC_BLEND = 1
STUDIO_ADJ = 58
BLEND_BYTES = 2 * COLOUR_PAYLOAD + 1 + STUDIO_ADJ
ARCHIVES = {'colour': ('STUDY2A.DAT', 'STUDY2B.DAT'), 'mono': ('MONO2A.DAT', 'MONO2B.DAT')}


@dataclass
class Archive:
    slot: int                               # 0: A (even generations), 1: B (odd)
    generation: int
    bank: int
    home: int
    kind: int
    builtin_favs: int
    records: list = field(default_factory=list)   # (flags, payload bytes)
    crc: int = 0


def look_from_copy(p):
    """look_t (58 bytes) at the start of a colour payload: a Look, or None when studioarchive.c valid_copy refuses it."""
    s = struct.unpack_from('45b', p)
    name = p[45:58]
    end = name.find(0)
    if end < 1 or name[12] != 0 or any(c < 32 or c > 126 or c == 64 for c in name[:end]):
        return None
    look = Look(list(s[0:12]), list(s[12:24]), list(s[24:36]), s[36], s[37], s[38], s[39], s[40], s[41], s[42],
                s[43], s[44], name[:end].decode('ascii'))
    ok = (all(-5 <= v <= 5 for v in look.sat) and all(-7 <= v <= 7 for v in look.hue + look.light)
          and look.wb_on in (0, 1) and -7 <= look.wb_ab <= 7 and -7 <= look.wb_gm <= 7 and -2 <= look.contrast <= 2
          and -2 <= look.sharpness <= 2 and -5 <= look.shading <= 5
          and all(-7 <= v <= 7 for v in (look.shadows, look.midtones, look.highlights)))
    return look if ok else None


def editor_ok(values):
    return len(values) == EV_COUNT and all(lo <= v <= hi for v, lo, hi in zip(values, EV_LO, EV_HI))


def colour_payload_ok(p):
    """studioarchive.c read_slot's checks of one colour record: the copy, then its sections."""
    if len(p) < COLOUR_PAYLOAD or look_from_copy(p) is None:
        return False
    if not editor_ok(struct.unpack_from(f'{EV_COUNT}b', p, 58)):
        return False
    at = COLOUR_PAYLOAD
    while at < len(p):
        if len(p) - at < 4 or p[at + 1]:
            return False
        tag, n = p[at], struct.unpack_from('<H', p, at + 2)[0]
        at += 4
        if n > len(p) - at:
            return False
        if tag == SEC_BLEND:
            if n < BLEND_BYTES or p[at + 2 * COLOUR_PAYLOAD] > 100:
                return False
            for part in (p[at:at + COLOUR_PAYLOAD], p[at + COLOUR_PAYLOAD:at + 2 * COLOUR_PAYLOAD]):
                part = bytearray(part)
                if not part[45]:
                    part[45] = ord('-')     # a blend's base may have no name (Neutral)
                if look_from_copy(bytes(part)) is None or not editor_ok(struct.unpack_from(f'{EV_COUNT}b', part, 58)):
                    return False
            adj = struct.unpack_from(f'{STUDIO_ADJ}b', p, at + 2 * COLOUR_PAYLOAD + 1)
            if any(not -24 <= v <= 24 for v in adj):
                return False
        at += n
    return True


def mono_payload_ok(p):
    if len(p) < MONO_PAYLOAD or _name_ok(p[:13]) is None:
        return False
    v = struct.unpack_from('10b', p, 13)
    return all(lo <= x <= hi for x, lo, hi in zip(v, MONO_LO, MONO_HI))


def parse_archive(data, slot, kind):
    """One archive slot file: an Archive, or raise ValueError (the module then keeps the pair read only)."""
    n = len(data)
    if n < 36 or data[:4] != b'CADR':
        raise ValueError('not a recipe archive')
    version, head, generation, bank, count, home, rkind, zero, favs, length = struct.unpack_from('<HHIIIbBHII', data, 4)
    if version != 2 or head != 32 or zero:
        raise ValueError('unknown archive version')
    if length != n:
        raise ValueError('incomplete file')
    crc = struct.unpack_from('<I', data, n - 4)[0]
    if crc32(data[:n - 4]) != crc:
        raise ValueError('checksum mismatch')
    if not generation or generation % 2 != slot or rkind != kind or not -1 <= home <= 2:
        raise ValueError('invalid archive header')
    if count > COPIES_MAX or (kind == REC_COLOUR and favs >> LOOK_MAX):
        raise ValueError('too many records or favourites')
    if kind == REC_MONO and bank:
        raise ValueError('invalid archive header')
    a = Archive(slot, generation, bank, home, rkind, favs, [], crc)
    at, end = 32, n - 4
    for i in range(count):
        if at + 4 > end:
            raise ValueError(f'record {i + 1}: past the end')
        size, k, flags = struct.unpack_from('<HBB', data, at)
        payload = data[at + 4:at + 4 + size]
        if k != kind or size > end - at - 4 or flags & ~REC_FAV:
            raise ValueError(f'record {i + 1}: malformed')
        ok = colour_payload_ok(payload) if kind == REC_COLOUR else mono_payload_ok(payload)
        if not ok:
            raise ValueError(f'record {i + 1}: a value out of range or a bad name')
        a.records.append((flags, payload))
        at += 4 + size
    if at != end:
        raise ValueError('invalid archive length')
    return a


def read_archives(card, folder, which):
    """(the newest valid Archive or None, {file name: problem}) for 'colour' or 'mono' in folder: studioarchive.c
    newest(). A pair with files but none valid is what the module keeps read only."""
    best, problems = None, {}
    for slot, name in enumerate(ARCHIVES[which]):
        data = card.get(f'{folder}/{name}')
        if data is None:
            continue
        try:
            a = parse_archive(data, slot, REC_COLOUR if which == 'colour' else REC_MONO)
        except ValueError as e:
            problems[name] = str(e)
            continue
        if best is None or a.generation > best.generation:
            best = a
    return best, problems


def write_archive(a):
    """The bytes of an Archive (recfile.c rec_open / rec_put / rec_close)."""
    body = bytearray(b'CADR' + struct.pack('<HHIIIbBHII', 2, 32, a.generation, a.bank, len(a.records), a.home,
                                           a.kind, 0, a.builtin_favs, 0))
    for flags, payload in a.records:
        body += struct.pack('<HBB', len(payload), a.kind, flags) + payload
    struct.pack_into('<I', body, 28, len(body) + 4)
    return bytes(body) + struct.pack('<I', crc32(bytes(body)))


def colour_payload(look):
    """A colour recipe record for a bank look, as CADCOLOR resolves a built-in look (cadcolor.c resolve) over neutral
    profile settings: look_t, then the editor values - the look's Hue, Lightness and Sharpness, everything else 0."""
    p = bytearray(COLOUR_PAYLOAD)
    struct.pack_into('45b', p, 0, *look.values())
    p[45:45 + len(look.name)] = look.name.encode('ascii')
    v = [0] * EV_COUNT
    v[0:12], v[12:24], v[39] = look.hue, look.light, look.sharpness
    struct.pack_into(f'{EV_COUNT}b', p, 58, *v)
    return bytes(p)

# ---------------------------------------------------------------- OMKit stores (OMKS version 1)


def parse_store(data, slot):
    """The persistent records {key: value bytes} and version of a store slot file (slot 1: .STA, odd versions; 2:
    .STB, even), or raise ValueError when core would not take it (store.c read_slot)."""
    if len(data) < 20:
        raise ValueError('shorter than the header')
    magic, ver_count, seq, size, crc = struct.unpack_from('<IIIII', data)
    if magic != 0x534b4d4f or ver_count & 0xffff != 1:
        raise ValueError('not an OMKit store (magic or version)')
    if size > len(data) - 20 or seq & 1 != slot & 1 or crc32(data[20:20 + size]) != crc:
        raise ValueError('length, slot or checksum')
    records, at, end = {}, 20, 20 + size
    while at < end:
        if at + 8 > end:
            raise ValueError('a record past the end')
        key, flags, _, length = struct.unpack_from('<HBBH', data, at)
        records[key] = data[at + 8:at + 8 + length]
        at += 8 + (length + 3 & ~3)
    if at != end:
        raise ValueError('records do not fill the length')
    return seq, records


def read_store(card, name):
    """(records of the newer intact slot or None, {file: problem}) for OMKIT/STORE/NAME.STA|.STB."""
    best, problems = None, {}
    for slot, ext in ((1, 'STA'), (2, 'STB')):
        path = f'OMKIT/STORE/{name}.{ext}'
        data = card.get(path)
        if data is None:
            continue
        try:
            seq, records = parse_store(data, slot)
        except ValueError as e:
            problems[path] = str(e)
            continue
        if best is None or seq > best[0]:
            best = (seq, records)
    return (best[1] if best else None), problems

# ---------------------------------------------------------------- CADWB's white balance

WB_ORDER = (0, 18, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9)    # the stock modes CADWB takes (wbrec.c wb_order)
KELVIN_STEPS = (2000, 2050, 2100, 2150, 2200, 2250, 2300, 2350, 2400, 2450, 2500, 2550, 2600, 2650, 2700, 2750, 2800,
                2900, 3000, 3100, 3200, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4200, 4400, 4600, 4800, 5000,
                5200, 5400, 5600, 5800, 6000, 6200, 6400, 6600, 6800, 7000, 7400, 7800, 8200, 8600, 9000, 9400, 9800,
                10000, 11000, 12000, 13000, 14000)
WB_SLOTS = ('cp1', 'cp2', 'cp3', 'mono1', 'mono2', 'mono3', 'other')


def wb_problem(mode, kelvin, ab, gm, stepped=True):
    """None when the white balance is one the stock firmware stores, else the reason."""
    if mode not in WB_ORDER:
        return f'mode {mode} is not a stock WB mode CADWB writes'
    if stepped and kelvin not in KELVIN_STEPS or not 2000 <= kelvin <= 14000:
        return f'Kelvin {kelvin} is not one of the camera\'s steps'
    if not -7 <= ab <= 7 or not -7 <= gm <= 7:
        return f'shift {ab},{gm} outside -7..7'
    return None
