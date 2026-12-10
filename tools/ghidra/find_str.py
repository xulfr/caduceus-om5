# Find ASCII text in the program's memory: each hit's address, the text around it and the references to its start.
# find_str.py TEXT [LIMIT=20] - case-insensitive; the hit's address is that of the string holding it (back to a 0 byte)
# @category OM5
import sys
sys.dont_write_bytecode = True
import json


def text_at(memory, address, limit=80):
    out = []
    for i in range(limit):
        try:
            b = memory.getByte(address.add(i)) & 0xff
        except Exception:
            break
        if b == 0:
            break
        out.append(chr(b) if 32 <= b < 127 else '.')
    return ''.join(out)


def string_start(memory, address, back=80):
    start = address
    for i in range(back):
        try:
            b = memory.getByte(start.subtract(1)) & 0xff
        except Exception:
            break
        if b == 0 or not 32 <= b < 127:
            break
        start = start.subtract(1)
    return start


def query(program, needle, limit):
    memory, refs, found, seen = program.getMemory(), program.getReferenceManager(), [], set()
    count = 0
    variants = set([needle, needle.lower(), needle.upper(), needle[:1].upper() + needle[1:].lower()])
    for text in sorted(variants):
        pattern = [ord(c) for c in text]
        raw = bytearray(pattern)
        for block in memory.getBlocks():
            if not block.isInitialized():
                continue
            at = block.getStart()
            while at is not None and len(found) < limit:
                hit = memory.findBytes(at, block.getEnd(), bytes(raw), None, True, None)
                if hit is None:
                    break
                start = string_start(memory, hit)
                key = start.getOffset()
                if key not in seen:
                    seen.add(key)
                    count += 1
                    rows = []
                    for ref in refs.getReferencesTo(start):
                        f = program.getFunctionManager().getFunctionContaining(ref.getFromAddress())
                        rows.append({'from': '0x%x' % ref.getFromAddress().getOffset(),
                                     'function': ('0x%x' % f.getEntryPoint().getOffset()) if f else None})
                        if len(rows) >= 8:
                            break
                    found.append({'address': '0x%x' % key, 'block': block.getName(),
                                  'text': text_at(memory, start), 'refs': rows})
                at = hit.add(1)
    return {'needle': needle, 'hits': found, 'truncated': len(found) >= limit,
            'scope': 'initialised memory; references are those the analysis found (a pointer table may hide others)'}


def run():
    args = getScriptArgs()
    if len(args) not in (1, 2) or not args[0]:
        raise ValueError('find_str.py TEXT [LIMIT=20]')
    return query(currentProgram, args[0], int(args[1]) if len(args) == 2 else 20)


if __name__ == '__main__':
    try:
        result = run()
    except Exception as e:
        result = {'error': str(e)}
    print('OM5_QUERY ' + json.dumps(result, sort_keys=True))
