"""The renderer block (core's drv_edp_shared) as one build lays it out.

OMKit moves these words between versions, so their places come from the build's own editor.c, not from numbers here:
`Edp(build).word['FULL']` is EDP_FULL, `.addr` the block's address, `.size` its length in bytes."""
import re

SOURCE = 'OMKit/src/platform/om5m2/fw1100/editor.c'
NEEDED = ('RENDERS', 'MODE', 'DRAWN', 'MLIST', 'STRIP', 'FULL', 'MODULE')


class Edp:
    def __init__(self, build):
        self.word = {n: int(v) for n, v in re.findall(r'^#define EDP_(\w+)[ \t]+(\d+)\b', (build / SOURCE).read_text(encoding='utf-8'), re.M)}
        missing = [n for n in NEEDED if n not in self.word]
        m = re.search(r'^\s*0x([0-9a-f]+)\s+drv_edp_shared\s*$', (build / 'OMKit/build/core.map').read_text(), re.M)
        if missing or not m:
            raise SystemExit(f'{build}: no {"EDP_" + ", EDP_".join(missing) if missing else "drv_edp_shared"} in this build')
        self.addr = int(m.group(1), 16)
        self.words = max(self.word[n] for n in NEEDED if n != 'MODULE') + 1
        self.size = 4 * self.words
        self.module = self.word['MODULE']       # the mode of a module's drawing
