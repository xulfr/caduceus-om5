"""Host tests: tools/omcard.py, tools/migrate_legacy_card.py and tools/return_to_stock.py (no camera, no emulator)."""
import contextlib
import io
from pathlib import Path
import re
import struct
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'card'))
import omcard  # noqa: E402
import migrate_legacy_card as mig  # noqa: E402
import return_to_stock as rts  # noqa: E402
from mklooks import looks_bin  # noqa: E402

STARTER = (ROOT / 'releases/v0.2.0-alpha1/LOOKS.BIN').read_bytes()     # every legacy release's LOOKS.BIN
CUSTOM = [{'name': 'My Look', 'hue': [1] * 12, 'light': [-1] * 12, 'sat': [2] * 12, 'wb': [3, -2], 'contrast': 1,
           'sharpness': -1, 'shading': 2, 'shadows': 1, 'midtones': 0, 'highlights': -1},
          {'name': 'Other', 'sat': [0] * 12}]


def store_file(slot_seq, records, size=64):
    """An OMKS slot file as OMKit's store.c save() writes it."""
    body = b''
    for key, value in records.items():
        body += struct.pack('<HBBHH', key, 1, 0, len(value), 0) + value + bytes(-len(value) % 4)
    head = struct.pack('<IIIII', 0x534b4d4f, 1 | len(records) << 16, slot_seq, len(body), omcard.crc32(body))
    flen = (20 + size + 511) & ~511
    return (head + body).ljust(flen, b'\0')


def run(fn, argv):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        rc = fn(argv)
    return rc, out.getvalue()


class Formats(unittest.TestCase):
    def test_starter_parses(self):
        self.assertEqual(len(omcard.parse_om5f(STARTER)), 10)

    def test_om5f_refusals(self):
        bad = bytearray(STARTER)
        bad[40] = 9                         # a hue of 9
        with self.assertRaises(ValueError):
            omcard.parse_om5f(bytes(bad))
        with self.assertRaises(ValueError):
            omcard.parse_om5f(STARTER[:-1])

    def test_archive_round_trip_and_checks(self):
        looks = omcard.parse_om5f(looks_bin(CUSTOM))
        a = omcard.Archive(1, 1, 1234, -1, omcard.REC_COLOUR, 0, [(0, omcard.colour_payload(l)) for l in looks])
        data = omcard.write_archive(a)
        back = omcard.parse_archive(data, 1, omcard.REC_COLOUR)
        self.assertEqual(back.records, a.records)
        self.assertEqual(omcard.look_from_copy(back.records[0][1]).values(), looks[0].values())
        with self.assertRaises(ValueError):
            omcard.parse_archive(data, 0, omcard.REC_COLOUR)     # an odd generation is slot B's
        broken = bytearray(data)
        broken[32 + 4 + 58 + 39] = 3                              # editor Sharpness 3: out of range
        with self.assertRaises(ValueError):
            omcard.parse_archive(bytes(broken), 1, omcard.REC_COLOUR)

    def test_store(self):
        f = store_file(3, {1: bytes([1, 9, 0x18, 0x15, 0xfd, 2, 0, 0])})
        seq, recs = omcard.parse_store(f, 1)
        self.assertEqual((seq, recs[1][:2]), (3, bytes([1, 9])))
        with self.assertRaises(ValueError):
            omcard.parse_store(f, 2)

    def test_stock_hashes_match_fetch_stock(self):
        text = (ROOT / 'tools/fetch_stock.py').read_text()
        self.assertEqual(set(re.findall(r"'sha256': '([0-9a-f]{64})'", text)), set(omcard.STOCK_FIRMWARE))

    def test_firmware_detection(self):
        fake = b'OE\x14\x80' + bytes(4) + struct.pack('<II', 0, 16) + bytes(16) + bytes(16) + bytes(32)
        self.assertEqual(omcard.firmware_kind('DCOLYMP/E1489999.BIN', fake), 'update')
        self.assertIsNone(omcard.firmware_kind('OMKIT/CORE.BIN', b'\0' * 100))


class Migration(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)
        self.legacy = self.dir / 'legacy'
        (self.legacy / 'OM5MOD').mkdir(parents=True)
        (self.legacy / 'OM5MOD/LOOKS.BIN').write_bytes(looks_bin(CUSTOM))
        (self.legacy / 'OM5MOD/CADUCEUS.BIN').write_bytes(b'card code')
        self.target = self.dir / 'target'
        (self.target / 'OMKIT/CADCOLOR').mkdir(parents=True)

    def tearDown(self):
        self.tmp.cleanup()

    def test_without_studio_copies_looks(self):
        rc, _ = run(mig.main, [str(self.legacy), str(self.target)])
        self.assertEqual(rc, 0)
        self.assertEqual((self.target / 'OMKIT/CADCOLOR/LOOKS.BIN').read_bytes(), looks_bin(CUSTOM))
        self.assertFalse((self.target / 'OMKIT/CADCOLOR/STUDY2B.DAT').exists())

    def test_studio_recipes_and_rerun(self):
        (self.target / 'OMKIT/CADCOLOR/STUDIO.BIN').write_bytes(STARTER)
        (self.target / 'OMKIT/CADCOLOR/LOOKS.BIN').write_bytes(STARTER)
        rc, out = run(mig.main, [str(self.legacy), str(self.target)])
        self.assertEqual(rc, 0, out)
        self.assertEqual((self.target / 'OMKIT/CADCOLOR/LOOKS.BIN').read_bytes(), STARTER)   # kept
        b = omcard.parse_archive((self.target / 'OMKIT/CADCOLOR/STUDY2B.DAT').read_bytes(), 1, omcard.REC_COLOUR)
        self.assertEqual((b.generation, b.bank, len(b.records)), (1, omcard.crc32(STARTER), 2))
        rc, out = run(mig.main, [str(self.legacy), str(self.target)])     # nothing new the second time
        self.assertIn('already a saved recipe', out)
        self.assertFalse((self.target / 'OMKIT/CADCOLOR/STUDY2A.DAT').exists())

    def test_appends_to_newest_generation(self):
        (self.target / 'OMKIT/CADCOLOR/STUDIO.BIN').write_bytes(STARTER)
        mine = omcard.parse_om5f(looks_bin([{'name': 'Mine', 'sat': [1] * 12}]))[0]
        old = omcard.Archive(1, 5, omcard.crc32(STARTER), 1, omcard.REC_COLOUR, 3,
                             [(1, omcard.colour_payload(mine))])
        (self.target / 'OMKIT/CADCOLOR/STUDY2B.DAT').write_bytes(omcard.write_archive(old))
        rc, _ = run(mig.main, [str(self.legacy), str(self.target)])
        self.assertEqual(rc, 0)
        a = omcard.parse_archive((self.target / 'OMKIT/CADCOLOR/STUDY2A.DAT').read_bytes(), 0, omcard.REC_COLOUR)
        self.assertEqual((a.generation, a.home, a.builtin_favs, len(a.records)), (6, 1, 3, 3))
        self.assertEqual(a.records[0], old.records[0])
        self.assertEqual(omcard.parse_archive((self.target / 'OMKIT/CADCOLOR/STUDY2B.DAT').read_bytes(), 1,
                                              omcard.REC_COLOUR).generation, 5)      # the old slot untouched

    def test_starter_only_adds_nothing(self):
        (self.legacy / 'OM5MOD/LOOKS.BIN').write_bytes(STARTER)
        (self.target / 'OMKIT/CADCOLOR/STUDIO.BIN').write_bytes(STARTER)
        rc, out = run(mig.main, [str(self.legacy), str(self.target)])
        self.assertEqual(rc, 0)
        self.assertEqual(out.count("already one of Studio's looks"), 10)

    def test_refuses_unreadable_archive_and_invalid_looks(self):
        (self.target / 'OMKIT/CADCOLOR/STUDIO.BIN').write_bytes(STARTER)
        (self.target / 'OMKIT/CADCOLOR/STUDY2A.DAT').write_bytes(b'CADR' + bytes(40))
        rc, out = run(mig.main, [str(self.legacy), str(self.target)])
        self.assertEqual(rc, 1)
        self.assertFalse((self.target / 'OMKIT/CADCOLOR/LOOKS.BIN').exists())   # refused: nothing written
        bad = bytearray(looks_bin(CUSTOM))
        bad[-1] = 1
        (self.legacy / 'OM5MOD/LOOKS.BIN').write_bytes(bytes(bad))
        rc, _ = run(mig.main, [str(self.legacy), str(self.dir / 'other')])
        self.assertEqual(rc, 1)

    def test_dry_run_writes_nothing(self):
        rc, out = run(mig.main, [str(self.legacy), str(self.target), '--dry-run'])
        self.assertEqual(rc, 0)
        self.assertIn('Would write', out)
        self.assertFalse((self.target / 'OMKIT/CADCOLOR/LOOKS.BIN').exists())


class ReturnToStock(unittest.TestCase):
    def card(self, files):
        return omcard.Card(files, 'test')

    def test_omkit_card(self):
        wb = bytes([1, 9]) + struct.pack('<H', 5400) + bytes([0xfd, 2, 0, 0])
        r = rts.check(self.card({
            'OMKIT/CORE.BIN': b'x', 'OMKIT/CADCOLOR/STUDIO.BIN': STARTER,
            'OMKIT/STORE/CADWB.STA': store_file(1, {1: wb}),
            'OMKIT/STORE/CREATPRF.STB': store_file(2, {1: bytes([2, 0, 0, 0])}),
            'OMKIT/OMKIT.INI': b'[CADWB]\r\ncp2 = 9,5400,-3,2\r\n', 'DCIM/100OMSYS/P1.JPG': b'j'}))
        self.assertEqual(r['fail'], [])
        self.assertEqual([d['path'] for d in r['delete']], ['OMKIT/'])
        self.assertIn('OMKIT/STORE/CADWB.STA', r['back_up'])
        self.assertTrue(any('Colour Profile 2' in m for m in r['ok']))

    def test_bad_wb_store_fails(self):
        wb = bytes([1, 9]) + struct.pack('<H', 5401) + bytes([0, 0, 0, 0])
        r = rts.check(self.card({'OMKIT/STORE/CADWB.STA': store_file(1, {2: wb})}))
        self.assertTrue(any('Kelvin 5401' in m for m in r['fail']))

    def test_firmware_in_package_fails_on_card_warns(self):
        fw = b'OE\x14\x80' + bytes(4) + struct.pack('<II', 0, 16) + bytes(64)
        files = {'DCOLYMP/E1489999.BIN': fw, 'OM5MOD/LOOKS.BIN': STARTER}
        self.assertTrue(rts.check(self.card(files), package=True)['fail'])
        r = rts.check(self.card(files))
        self.assertEqual(r['fail'], [])
        self.assertTrue(r['warn'])
        self.assertIn('OM5MOD/', [d['path'] for d in r['delete']])

    def test_zip_cli(self):
        with tempfile.TemporaryDirectory() as tmp:
            z = Path(tmp) / 'card.zip'
            with zipfile.ZipFile(z, 'w') as f:
                f.writestr('OMKIT/CADCOLOR/LOOKS.BIN', STARTER)
            rc, out = run(rts.main, [str(z)])
        self.assertEqual(rc, 0)
        self.assertIn('package', out)


if __name__ == '__main__':
    unittest.main()
