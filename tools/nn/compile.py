"""From a network and its whole-number weights to what the image engine runs: a program, and a blob for main memory
(the list of entries, weights, a run of zeros, then room for the picture and the maps).

Every choice is made here: which rows are in lane memory, when a transfer starts, where the engine waits for it. The
engine runs its transfers one at a time in the order given, beside the program; `Plan` keeps that queue and puts in the
waits. A map in main memory is row by row, in a row channel by channel, each channel whole vectors of 32 pixels.

The list may be in pieces, each a job of its own (`split`): between two of them the engine is free for the camera's own
jobs, which wait in line behind ours (D360). Nothing is kept in the engine from one layer to the next, so a piece begins with
a layer.

A layer's output is written over its input where nothing else needs the input (D174): the rows already used are free."""
import struct
from collections import deque

import net
import routines as r

LANES, VEC = 32, 64
LANE_VECTORS = 1024
TABLES, TABLES_SIZE = 0x1c00, 0x300
WAITS = 4


def vectors(width):
    return max(1, width // LANES)


class Data:
    """A block of the blob, 64-byte aligned"""

    def __init__(self, data):
        self.data = bytes(data) + bytes(-len(data) % 64)
        self.at = None


class Plan:
    def __init__(self, layers, weights, width=net.WIDTH, height=net.HEIGHT, keep=False, split=()):
        """split: the names of the layers that begin a new piece"""
        self.layers, self.weights, self.keep = layers, weights, keep
        self.shape = net.shapes(layers, width, height)
        self.program = r.Program()
        self.entries, self.chunks = [], [[]]
        self.queue, self.done = deque(), set()
        self.blocks, self.events, self.base = [], [], {}
        self.tag, self.low = 0, 0
        self.lane_top = {}
        self.marks, self.cuts, self.pieces = [], [], [0]      # pieces: the chunk each begins with
        self.zero = self.block(bytes(max(width * 4, 24 * VEC)))
        for n in layers:
            if n.name in split:
                self.end_piece()
                if len(self.chunks) % 2:     # a job's first chunk goes to the first half of the list's place (routines.start)
                    self.chunks.append([])
                self.pieces.append(len(self.chunks))
                self.chunks.append([])
            self.marks.append((n.name, len(self.chunks) - 1, len(self.chunks[-1])))
            self.events = []
            getattr(self, n.kind)(n)
            self.place(n)
            self.cuts.append((n.name, len(self.chunks) - 1, len(self.chunks[-1]), len(self.queue)))
        self.finish()

    # the list -----------------------------------------------------------------------------------------------

    def words_left(self):
        return r.LIST_CHUNK // 4 - sum(len(e) for e in self.chunks[-1])

    def emit(self, *entry):
        if not self.chunks[-1]:              # the first of a piece
            self._next_chunk_load()
        room = len(entry) + 2 + len(self.queue) // WAITS + 2
        if self.words_left() < room:
            tag = ('list', len(self.chunks))
            self._wait_entries(self._waits(tag))
            slot = r.LIST + r.LIST_CHUNK * (len(self.chunks) % 2)
            self.chunks[-1].append((self.program.at['goto'], slot))
            assert self.words_left() >= 0
            self.chunks.append([])
            self._next_chunk_load()
        self.chunks[-1].append(entry)

    def _next_chunk_load(self):
        """The chunk after the current one, into the other half"""
        n = len(self.chunks)
        self.queue.append(('list', n))
        self.chunks[-1].append((self.program.at['local'], r.LIST_CHUNK // 4, r.LIST_CHUNK // 16, ('list', n),
                                r.LIST + r.LIST_CHUNK * (n % 2)))

    def _waits(self, tag):
        n = 0
        if tag in self.queue:
            while True:
                n += 1
                t = self.queue.popleft()
                self.done.add(t)
                if t == tag:
                    break
        return n

    def _wait_entries(self, n):
        while n:
            k = min(n, WAITS)
            self.chunks[-1].append((self.program.at['wait', k],))
            n -= k

    def need(self, tag):
        """Wait until transfer `tag` is over"""
        if tag in self.queue:
            n = self._waits(tag)
            while n:
                k = min(n, WAITS)
                self.emit(self.program.at['wait', k])
                n -= k

    def transfer(self, kind, units, lines, main, mem):
        self.tag += 1
        tag = self.tag
        self.emit(self.program.at[kind], units, lines, main, mem)     # may itself turn to a new chunk
        self.queue.append(tag)
        return tag

    def load(self, n, main, lane):
        return self.transfer('in16', n, 4 * n, main, lane * VEC)

    def load_rows(self, name, row, rows, lane):
        c, _, w = self.shape[name]
        size = c * vectors(w)
        self.events.append(('load', name, row * size * VEC, (row + rows) * size * VEC))
        return self.load(rows * size, (name, row * size * VEC), lane)

    def store_rows(self, name, row, rows, lane):
        c, _, w = self.shape[name]
        size = c * vectors(w)
        self.events.append(('store', name, row * size * VEC, (row + rows) * size * VEC))
        return self.transfer('out16', rows * size, 4 * rows * size, (name, row * size * VEC), lane * VEC)

    def local(self, block, offset, size, mem):
        size += -size % 16
        return self.transfer('local', size // 4, size // 16, (block, offset), mem)

    def block(self, data):
        b = Data(data)
        self.blocks.append(b)
        return b

    def run(self, name, args, *entry):
        self.emit(self.program.routine(name, *args), *entry)

    # 1 x 1 --------------------------------------------------------------------------------------------------

    def weights_1x1(self, conv, across, groups, room):
        """The weights of a 1 x 1 layer as records, in pieces that fit half of `room` (or whole, if it fits), and what
        stays the same for every band: `groups`, a list of [(in, out), ...] tables"""
        pair = 'vectors' if across > 1 else 'outputs'
        two = pair == 'outputs'
        outs, terms = conv.w.shape
        records = []
        for o in range(0, outs, 2 if two else 1):
            if two:
                body = [conv.bias[o], conv.bias[o + 1], *conv.w[o:o + 2].T.reshape(-1)]
            else:
                body = [conv.bias[o], *conv.w[o]]
            records.append(struct.pack(f'<{len(body)}h', *map(int, body)))
        size = len(records[0])
        whole = len(records) * size + 16 <= room
        per = len(records) if whole else (room // 2 - 16) // size
        assert per >= 1, 'a record of weights does not fit local memory'
        pieces = [records[i:i + per] for i in range(0, len(records), per)]
        tables = b''
        spans = []
        for g in groups:
            spans.append(TABLES + len(tables))
            for i, (a, b) in enumerate(g):
                last = i == len(g) - 1
                tables += struct.pack('<5h', a, b, -10 * i if last else 10, size if last else 0,
                                      (2 if two else across) if last else 0)
        tables += bytes(-len(tables) % 16)
        assert len(tables) <= TABLES_SIZE
        self.tables = self.local(self.block(tables), 0, len(tables), TABLES)
        blocks = [self.block(b''.join(p)) for p in pieces]
        return dict(args=(terms, across, pair), pieces=pieces, blocks=blocks, size=size, spans=spans, whole=whole,
                    base=r.WEIGHTS + r.WEIGHTS_SIZE - room, room=room, shift=conv.shift, leak=conv.leak, at={}, count=0,
                    step=per * (2 if two else across), groups=[len(g) for g in groups])

    def fetch_1x1(self, p, index):
        """Start loading piece number `index`, counted over the whole layer"""
        i = index % len(p['pieces'])
        if p['whole'] and index:
            return
        slot = p['base'] + (index % 2) * (p['room'] // 2 & ~15)
        p['at'][index] = slot, self.local(p['blocks'][i], 0, len(p['pieces'][i]) * p['size'], slot)

    def run_1x1(self, p, band, bands, which=0):
        n = len(p['pieces'])
        self.need(self.tables)
        for i in range(n):
            index = band * n + i
            slot, tag = p['at'][0 if p['whole'] else index]
            if index + 1 < bands * n:
                self.fetch_1x1(p, index + 1)
            self.need(tag)
            self.run('pw', p['args'], len(p['pieces'][i]) * p['groups'][which], p['spans'][which], slot, i * p['step'],
                     p['shift'], p['leak'])

    def lanes(self, name, **sizes):
        at, out = 0, {}
        for k, n in sizes.items():
            out[k], at = at, at + n
        assert at <= LANE_VECTORS, f'{name}: {at} vectors of lane memory, there are {LANE_VECTORS}'
        self.lane_top[name] = at
        return out

    # the layers ---------------------------------------------------------------------------------------------

    def stem(self, n):
        (_, h, w), (o, oh, ow) = self.shape['image'], self.shape[n.name]
        across, raw = vectors(ow), w * 4 // LANES
        assert ow % 64 == 0
        rows, need = 2, 5
        line = 9 * across
        m = self.lanes(n.name, split=need * line, out=rows * o * across, raw=need * raw)
        groups = [[(m['split'] + 2 * q * line + x, m['out'] + q * o * across + x) for q in range(rows)
                   for x in range(0, across, 2)]]
        p = self.weights_1x1(self.weights[n.name], across, groups, r.WEIGHTS_SIZE)
        self.fetch_1x1(p, 0)

        def fetch(band):
            first, tag = 2 * rows * band - 1, None
            if first < 0:
                self.transfer('in8', raw, w * 4 // 16, (self.zero, 0), m['raw'] * VEC)
            lo = max(first, 0)
            count = first + need - lo
            self.events.append(('load', 'image', lo * w * 4, (lo + count) * w * 4))
            return self.transfer('in8', count * raw, count * w * 4 // 16, ('image', lo * w * 4),
                                 (m['raw'] + (lo - first) * raw) * VEC)
        bands = oh // rows
        tag, out = fetch(0), None
        for b in range(bands):
            self.need(tag)
            for i in range(need):
                self.run('split', (w,), m['raw'] + i * raw, m['split'] + i * line)
            if b + 1 < bands:
                tag = fetch(b + 1)
            if out:
                self.need(out)
            self.run_1x1(p, b, bands)
            out = self.store_rows(n.name, b * rows, rows, m['out'])

    def dsc(self, n):
        src = n.inputs[0]
        (c, h, w), (o, oh, ow) = self.shape[src], self.shape[n.name]
        across, wide, step = vectors(ow), vectors(w), n.step
        rows = 2 if across == 1 else 1
        slots = rows + 2 if step == 1 else 2 * rows + 1
        dw, pw = self.weights[n.name]
        m = self.lanes(n.name, zero=(r.ZERO_BEFORE + 1) * wide, ring=slots * c * wide, mid=rows * c * across,
                       out=rows * o * across)
        records = b''.join(struct.pack('<10h', int(dw.bias[i]), *map(int, dw.w[i])) for i in range(c))
        groups = [[(m['mid'] + q * c * across + x, m['out'] + q * o * across + x) for q in range(rows)
                   for x in range(0, across, 2)]]
        size = len(records) + -len(records) % 16
        zeros = self.load((r.ZERO_BEFORE + 1) * wide, (self.zero, 0), m['zero'])
        got_dw = self.local(self.block(records), 0, len(records), r.WEIGHTS)
        p = self.weights_1x1(pw, across, groups, r.WEIGHTS_SIZE - size)
        self.fetch_1x1(p, 0)
        have, bands, out = {}, oh // rows, None

        def rows_of(band):
            first = band * rows * step - 1
            return range(first, first + slots)

        def fetch(band):
            """The rows of `band` not yet in the ring, whole runs at a time"""
            new = [y for y in rows_of(band) if 0 <= y < h and y not in have]
            while new:
                run = 1
                while run < len(new) and new[run] % slots == new[0] % slots + run:
                    run += 1
                tag = self.load_rows(src, new[0], run, m['ring'] + new[0] % slots * c * wide)
                for y in new[:run]:
                    have[y] = tag
                new = new[run:]
        fetch(0)
        self.need(zeros)
        self.need(got_dw)
        half = ow < LANES
        for b in range(bands):
            ptr = []
            for y in rows_of(b):
                if 0 <= y < h:
                    self.need(have[y])
                    ptr += [m['ring'] + y % slots * c * wide, wide]
                else:
                    ptr += [m['zero'] + r.ZERO_BEFORE * wide, 0]
            self.run('dw', (step, across, rows, half), c, r.WEIGHTS, dw.shift, dw.leak, *ptr,
                     *[m['mid'] + q * c * across for q in range(rows)])
            if b + 1 < bands:
                fetch(b + 1)
            if out:
                self.need(out)
            self.run_1x1(p, b, bands)
            out = self.store_rows(n.name, b * rows, rows, m['out'])

    def pw(self, n):
        o, h, w = self.shape[n.name]
        across = vectors(w)
        rows = 2 if across == 1 else 1
        parts = [(i.rstrip('^'), i.endswith('^')) for i in n.inputs]
        c = net.inputs(n, self.shape)
        small = sum(self.shape[i][0] * vectors(self.shape[i][2]) for i, up in parts if up)
        m = self.lanes(n.name, a=rows * c * across, b=rows * c * across, small_a=small, small_b=small, out=rows * o * across)
        groups = [[(m[s] + q * c * across + x, m['out'] + q * o * across + x) for q in range(rows)
                   for x in range(0, across, 2)] for s in 'ab']
        p = self.weights_1x1(self.weights[n.name], across, groups, r.WEIGHTS_SIZE)
        self.fetch_1x1(p, 0)

        def fetch(band):
            """Loads of a band; gives the last one's tag and the enlarging still to run"""
            s, tag, ups = 'ab'[band % 2], None, []
            for q in range(rows):
                at, low = m[s] + q * c * across, m['small_' + s]
                for i, up in parts:
                    ci, hi, wi = self.shape[i]
                    y = band * rows + q
                    if up:
                        if y % 2 == 0 or rows == 1:
                            tag = self.load_rows(i, y // 2, 1, low)
                        per = 4
                        assert ci * vectors(wi) % per == 0
                        ups.append(((wi < LANES,), ci * vectors(wi) // per, low, at))
                        low += ci * vectors(wi)
                    else:
                        tag = self.load_rows(i, y, 1, at)
                    at += ci * across
            return tag, ups
        bands, out = h // rows, None
        now = fetch(0)
        for b in range(bands):
            tag, ups = now
            self.need(tag)
            for args, *entry in ups:
                self.run('up', args, *entry)
            if b + 1 < bands:
                now = fetch(b + 1)
            if out:
                self.need(out)
            self.run_1x1(p, b, bands, b % 2)
            out = self.store_rows(n.name, b * rows, rows, m['out'])

    # main memory --------------------------------------------------------------------------------------------

    def bytes_of(self, name):
        c, h, w = self.shape[name]
        return w * h * 4 if name == 'image' else c * h * vectors(w) * VEC

    def place(self, n):
        """The layer's output: over its input if this is the input's last reader, else below everything still needed"""
        if not self.base:
            self.base['image'] = 0
            self.live = {'image'}
        index = self.layers.index(n)
        later = {i.rstrip('^') for q in self.layers[index + 1:] for i in q.inputs}
        size = self.bytes_of(n.name)
        chosen = None
        dying = [i.rstrip('^') for i in n.inputs if i.rstrip('^') not in later]

        def clear(at, names):
            return all(at + size <= self.base[i] or at >= self.base[i] + self.bytes_of(i) for i in names)
        if not self.keep:
            for src in dying:
                bound, least = self.bytes_of(src) - size, float('inf')
                for kind, name, lo, hi in reversed(self.events):
                    if kind == 'load' and name == src:
                        least = min(least, lo)
                    if kind == 'store' and least < float('inf'):
                        bound = min(bound, least - hi)
                at = self.base[src] + (bound & ~63)
                if clear(at, [i for i in self.live if i != src]):
                    chosen = at
                    break
        if chosen is None:
            # the highest free place in the memory already used, else new room below it
            names = list(self.base) if self.keep else list(self.live)
            top = self.bytes_of('image')
            places = [at for at in [top - size] + [self.base[i] - size for i in names]
                      if at >= self.low and clear(at, names)]
            chosen = max(places) if places else min(self.base[i] for i in names) - size
        self.base[n.name] = chosen
        self.live = {i for i in self.live | {n.name} if i in later or i in net.HEADS or i == n.name}
        self.low = min(self.low, chosen)

    def end_piece(self):
        self.emit(self.program.at['stop'])   # may turn to a new chunk, which loads one more
        self.chunks[-1].pop()
        while self.queue:                    # nothing may be under way at the end, that chunk included
            self.need(self.queue[-1])
        self.chunks[-1].append((self.program.at['stop'],))
        assert self.words_left() >= 0

    def finish(self):
        self.end_piece()
        image = []
        chunks = [[w for e in c for w in e] for c in self.chunks]
        at = r.LIST_CHUNK * (len(chunks) + 1)
        for b in self.blocks:
            b.at, at = at, at + len(b.data)
        self.arena, high = at, max(self.base[i] + self.bytes_of(i) for i in self.base)
        self.size = at + high - self.low

        def resolve(w):
            if not isinstance(w, tuple):
                return int(w)
            what, off = w
            if what == 'list':
                return off * r.LIST_CHUNK
            return off + (what.at if isinstance(what, Data) else self.address(what))
        for c in chunks:
            image += [resolve(w) & 0xffffffff for w in c] + [0] * (r.LIST_CHUNK // 4 - len(c))
        image += [0] * (r.LIST_CHUNK // 4)
        self.blob = struct.pack(f'<{len(image)}I', *image) + b''.join(b.data for b in self.blocks)
        assert len(self.blob) == self.arena

    def cut(self, name):
        """(byte offset in the list, words): written there, they end the job after layer `name`, its transfers waited for"""
        chunk, entries, n = next(c[1:] for c in self.cuts if c[0] == name)
        at = sum(len(e) for e in self.chunks[chunk][:entries])
        words = []
        while n:
            words.append(self.program.at['wait', min(n, WAITS)])
            n -= min(n, WAITS)
        words.append(self.program.at['stop'])
        assert at + len(words) <= r.LIST_CHUNK // 4
        return chunk * r.LIST_CHUNK + 4 * at, words

    def address(self, name):
        """A map's place in the blob"""
        return self.arena + self.base[name] - self.low
