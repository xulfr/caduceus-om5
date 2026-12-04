"""The card file's own checks before it is copied to a card (patch.py check_card), on a synthetic base: format 2
(tools/mkcardblock.py card2), the release's base id, the CRC-32, the body bounds, each table entry inside the image,
a hook inside one 16-byte line, clear of the base's own edits, and expecting the base's bytes."""
import hashlib
import struct
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))
import patch  # noqa: E402
import mkcardblock as mc  # noqa: E402

LO = 0x60021020


class CardFileTests(unittest.TestCase):
    def setUp(self):
        self.main = bytearray(0x100000)
        for k in range(0, len(self.main), 4):
            struct.pack_into('<I', self.main, k, k * 2654435761 & 0xffffffff)
        self.main = bytes(self.main)
        self.base = {'base_id': '0x12345678', 'main': {'edits': [{'address': hex(LO + 0x8000), 'bytes': '00' * 16}]}}

    def card(self, entries, base_id=0x12345678):
        body = bytes(128)
        hlen = mc.F2_HDR + sum((8 + 2 * len(e[4]) + 3) // 4 * 4 for e in entries)
        hlen += -hlen % 64
        start = mc.F2_BUF_C + hlen
        return mc.card2(entries, body, base_id=base_id, init=start, start=start + 4)

    def entry(self, offset, new, kind=mc.KIND_DATA):
        return (LO + offset, kind, 0, self.main[offset:offset + len(new)], new)

    def check(self, data):
        rel = {'base_id': self.base['base_id'], 'card_block': {'sha256': hashlib.sha256(data).hexdigest()}}
        return patch.check_card(data, rel, self.base, self.main)

    def test_good(self):
        data = self.card([self.entry(0x100, b'\x01\x02\x03'), self.entry(0x203, b'\xdc\0\0\0\0', mc.KIND_HOOK)])
        self.assertEqual(self.check(data), 2)

    def test_hook_limit(self):
        # loader.s ld_sites keeps at most LD_SITES (512) hook sites and refuses a longer table (step 10)
        hooks = [self.entry(0x10000 + 16 * k, self.main[0x10000 + 16 * k:][:1], mc.KIND_HOOK)
                 for k in range(mc.HOOKS_MAX + 1)]
        self.assertEqual(patch.CARD_HOOKS, mc.HOOKS_MAX)
        self.assertEqual(self.check(self.card(hooks[:-1])), mc.HOOKS_MAX)
        with self.assertRaises(AssertionError):
            self.card(hooks)
        data = bytearray(self.card(hooks[:-1] + [self.entry(0x20000, self.main[0x20000:][:1])]))
        last = 64 + 12 * mc.HOOKS_MAX                     # forge the extra data entry into a hook, as card2 refuses
        data[last + 6] = mc.KIND_HOOK
        struct.pack_into('<I', data, 20, __import__('zlib').crc32(bytes(data[24:])))
        with self.assertRaisesRegex(patch.Refuse, 'more than 512 hooks'):
            self.check(bytes(data))

    def test_refusals(self):
        good = [self.entry(0x100, b'\x01\x02\x03')]
        with self.assertRaisesRegex(patch.Refuse, 'base'):
            self.check(self.card(good, base_id=0x12345679))
        bad = bytearray(self.card(good))
        bad[-1] ^= 1
        with self.assertRaisesRegex(patch.Refuse, 'CRC'):
            self.check(bytes(bad))
        stale = list(good[0])
        stale[3] = b'\xff\xff\xff'
        with self.assertRaisesRegex(patch.Refuse, 'not the base'):
            self.check(self.card([tuple(stale)]))
        with self.assertRaisesRegex(patch.Refuse, 'overlaps'):
            self.check(self.card([self.entry(0x800e, b'\x01\x02\x03\x04')]))
        crossing = bytearray(self.card([self.entry(0x20d, b'\xdc\0\0\0\0')]))   # 0x6002122d..31: card2 refuses
        crossing[64 + 6] = mc.KIND_HOOK                                               # such a hook; forge one
        struct.pack_into('<I', crossing, 20, __import__('zlib').crc32(bytes(crossing[24:])))
        with self.assertRaisesRegex(patch.Refuse, 'line'):
            self.check(bytes(crossing))
        entry_out = bytearray(self.card(good))
        struct.pack_into('<I', entry_out, 28, 0x63700000)                              # init outside the body
        struct.pack_into('<I', entry_out, 20, __import__('zlib').crc32(bytes(entry_out[24:])))
        with self.assertRaisesRegex(patch.Refuse, 'entry point'):
            self.check(bytes(entry_out))


if __name__ == '__main__':
    unittest.main()
