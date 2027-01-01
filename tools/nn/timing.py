"""How long a compiled network takes on the engine: the words each entry runs, and the transfers beside them.

Times from nsud-dev's measurements on an E-M5 Mark III (docs/features/nn-engine-program.md): 3.471 ns a word, transfers one
at a time beside the words, about 33 ns more for a word's first run. Not measured on an OM-5 Mark II."""
from collections import deque

import net

WORD, FIRST, JOB = 3.471, 33.0, 62e3         # ns
COMMAND = {'in16': (196, 4.35), 'in8': (196, 4.35), 'out16': (265, 3.75), 'local': (208, 1.15)}   # ns, bytes a ns


def estimate(plan):
    """(total ms, name -> (ms, words, ms waited))"""
    names = {v: k for k, v in plan.program.at.items()}
    ends = plan.marks[1:] + [(None, len(plan.chunks), 0)]
    layers, now, free, queue = {}, FIRST * 400, 0.0, deque()
    where = 0
    for ci, chunk in enumerate(plan.chunks):
        for ei, e in enumerate(chunk):
            while where < len(ends) - 1 and (ci, ei) >= ends[where][1:]:
                where += 1
            name = plan.marks[where][0]
            ms, words, waited = layers.get(name, (0, 0, 0))
            kind, start = names[e[0]], now
            if kind in COMMAND:
                n = 25
                cmd, rate = COMMAND[kind]
                free = max(free, now + n * WORD) + cmd + e[2] * 16 / rate
                queue.append(free)
            elif kind == 'goto':
                n = 13
            elif kind == 'stop':
                n = 14
            elif kind[0] == 'wait':
                n = kind[1] + 9
                t = now
                for _ in range(kind[1]):
                    now = max(now, queue.popleft())
                waited += now - t
            else:
                x = plan.program.routines[kind]
                passes = {'pw': e[1], 'dw': e[1], 'split': kind[1] // 64, 'up': e[1]}[kind[0]]
                n = x.before + passes * x.loop + 9
            now += n * WORD
            layers[name] = ms + (now - start) / 1e6, words + n, waited
    total = (now + JOB * len(plan.pieces)) / 1e6
    return total, {k: (ms, w, t / 1e6) for k, (ms, w, t) in layers.items()}


def split(plan, most):
    """The layers that begin a piece of their own: the fewest pieces of whole layers of which none takes longer than `most`
    ms, and of those the ones whose longest is shortest (D360)"""
    layers = estimate(plan)[1]
    names, ms = list(layers), [v[0] for v in layers.values()]

    def pieces(limit):
        begin, now = [], 0.0
        for n, t in zip(names, ms):
            if now and now + t > limit:
                begin, now = begin + [n], 0.0
            now += t
        return begin
    sums = sorted({sum(ms[i:j]) for i in range(len(ms)) for j in range(i + 1, len(ms) + 1)})
    sums = [s for s in sums if max(ms) <= s]
    fewest = len(pieces(max(most, sums[0])))
    return pieces(next(s for s in sums if len(pieces(s)) <= fewest))


def report(plan):
    total, layers = estimate(plan)
    shape = plan.shape
    cost = net.cost(plan.layers, shape['image'][2], shape['image'][1])
    lines = [f'{"layer":6}{"map":>14}{"M mul-add":>11}{"weights":>9}{"ms":>8}{"waiting":>9}{"mul-add/word":>14}{"lane":>6}']
    for n, (ms, words, waited) in layers.items():
        c, h, w = shape[n]
        m, k = cost[n]
        lines.append(f'{n:6}{f"{c}x{w}x{h}":>14}{m / 1e6:11.2f}{k:9}{ms:8.2f}{waited:9.2f}{m / words:14.1f}'
                     f'{plan.lane_top[n]:6}')
    begins = [0] + [i for i, c in enumerate(plan.marks) if c[1] in plan.pieces[1:] and not c[2]]
    times = [v[0] for v in layers.values()]
    for a, b in zip(begins, begins[1:] + [len(times)]):
        if len(begins) > 1:
            lines.append(f'piece {plan.marks[a][0]} to {plan.marks[b - 1][0]}: {sum(times[a:b]):.2f} ms')
    m, k = (sum(v[i] for v in cost.values()) for i in (0, 1))
    lines.append(f'total: {m / 1e6:.1f} M multiply-adds, {k} weights, {total:.2f} ms a pass, {len(plan.program.words)} words '
                 f'of program, blob {plan.arena / 1024:.0f} KB, with maps {plan.size / 1024:.0f} KB')
    return '\n'.join(lines)
