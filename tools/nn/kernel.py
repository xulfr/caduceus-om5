"""Software pipelining for the image engine: one loop pass, placed op by op, folded into a loop of `length` words.

A `Kernel` holds one pass of a loop in flat time. Each op has a unit, a word, and results that arrive a known number of
words later. Two passes start `length` words apart, so a slot taken at word t is taken at t mod length for good.
`words()` gives the lead-in (what the first pass does before the loop's window) and the loop itself; the window ends with
the pass's last op, so nothing needs to run after the loop. Ops in the lead-in also run once too often at the end: they
may load, never store.

Times and registers: a unit reads the state from before its word, a port writes at the end of its word. A virtual
register is live from the word after its write to its last read; two values share a register when they never overlap,
modulo the loop."""
from fenykl.dsp import A, B, F0, F1, F2, F3, G, L0, L1, L2, L3, NOP, O, U

FILES = {f.name: f for f in (A, B, F0, F1, F2, F3, G, L0, L1, L2, L3, O, U)}


class V:
    """A virtual register: written at the end of word `t`, read last at word `last`"""

    def __init__(self, file):
        self.file, self.t, self.first, self.last, self.reg = file, None, None, None, None

    def use(self, t):
        assert self.t is None or self.t < t, f'{self.file} read at {t}, written at {self.t}'
        self.first = t if self.first is None else min(self.first, t)
        self.last = t if self.last is None else max(self.last, t)
        return self


class Kernel:
    def __init__(self, length, fixed=()):
        """`fixed`: physical registers the program keeps for itself (state over passes, constants)"""
        self.length, self.ops, self.taken, self.fixed = length, [], {}, set(fixed)
        self.values, self.stores = [], []

    # placing ------------------------------------------------------------------------------------------------

    @staticmethod
    def _ports(results):
        from fenykl.dsp import to
        out = []
        for dst, src, lag in results:
            file = dst.file
            p = to(file[0], src)
            out.append((('port', p.spec.enable.id), lag))
            out.append((('bus', src.name), lag))
        return out

    def _slots(self, unit, t, results, busy):
        s = {((unit,), t % self.length)} if unit else set()
        s |= {(k, (t + lag) % self.length) for k, lag in self._ports(results)}
        s |= {(('bus', b), (t + lag) % self.length) for b, lag in busy}
        return s

    def free(self, unit, t, results=(), busy=()):
        return not any(x in self.taken for x in self._slots(unit, t, results, busy))

    def put(self, unit, build, lo, hi=None, results=(), uses=(), busy=(), late=True, store=False):
        """Place an op in a word of lo..hi (the latest free one, or the earliest). `build(t)` gives the word's part, with
        `reg` for virtual registers; `results` are (register, source, lag); `uses` the virtual registers it reads"""
        hi = lo if hi is None else hi
        times = range(hi, lo - 1, -1) if late else range(lo, hi + 1)
        for t in times:
            if self.free(unit, t, results, busy):
                break
        else:
            raise RuntimeError(f'no free word for {unit} in {lo}..{hi} (loop of {self.length})')
        for x in self._slots(unit, t, results, busy):
            self.taken[x] = True
        for dst, _, lag in results:
            if isinstance(dst, V):
                if dst.t is not None:        # written again: one register, live from the first write on
                    dst.t = min(dst.t, t + lag)
                    continue
                dst.t = t + lag
                if dst.last is not None:
                    assert dst.first > dst.t, f'{dst.file} written at {dst.t}, read at {dst.first}'
                if dst not in self.values:
                    self.values.append(dst)
        for v in uses:
            if isinstance(v, V):
                v.use(t)
        self.ops.append((t, build, tuple(results)))
        if store:
            self.stores.append(t)
        return t

    # registers ----------------------------------------------------------------------------------------------

    def allocate(self):
        used = {}
        for v in sorted(self.values, key=lambda v: (v.file.name, v.t)):
            last = max(v.last if v.last is not None else v.t + 1, v.t + 1)
            n = last - v.t
            if n > self.length:
                raise RuntimeError(f'a value of {v.file} lives {n} words, the loop has {self.length}')
            live = {(v.t + 1 + i) % self.length for i in range(n)}
            for i in range(v.file.size):
                r = v.file[i]
                if r.index in (0, 31) and v.file in (A, B, G) or r in self.fixed or used.get(r, set()) & live:
                    continue
                used.setdefault(r, set()).update(live)
                v.reg = r
                break
            else:
                raise RuntimeError(f'out of registers in {v.file}')
        return {f: sum(1 for r in used if r.file.name == f) for f in {r.file.name for r in used}}

    def words(self, end=None):
        """(lead-in, loop): bundles. `end`: the first word after the window (default: after the last op)"""
        from fenykl.dsp import to
        self.allocate()
        events = {}
        for t, build, results in self.ops:
            events.setdefault(t, []).append(build(t) if build else None)
            for dst, src, lag in results:
                events.setdefault(t + lag, []).append(to(phys(dst), src))
        first, last = min(events), max(events) + 1
        end = last if end is None else end
        assert end >= last
        start = end - self.length
        assert not self.stores or min(self.stores) >= start, 'a store in the lead-in'

        def word(parts):
            w = NOP
            for p in parts:
                if p is not None:
                    w = w | p
            return w
        lead = []
        for tau in range(first, start):
            parts, k = [], 0
            while tau - k * self.length >= first:
                parts += events.get(tau - k * self.length, [])
                k += 1
            lead.append(word(parts))
        loop = [[] for _ in range(self.length)]
        for t, parts in events.items():
            loop[(t - start) % self.length] += parts
        return lead, [word(p) for p in loop]


def phys(r):
    return r.reg if isinstance(r, V) else r
