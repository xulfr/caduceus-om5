# The instructions from ADDRESS on: address, bytes and text, as Ghidra's listing has them.
# disasm.py ADDRESS [COUNT=24] - at most 200; stops at the first address with no instruction
# @category OM5
import sys
sys.dont_write_bytecode = True
import json


def query(program, start, count):
    listing, rows, at = program.getListing(), [], start
    for _ in range(count):
        ins = listing.getInstructionAt(at)
        if ins is None:
            rows.append({'address': '0x%x' % at.getOffset(), 'text': None})
            break
        rows.append({'address': '0x%x' % at.getOffset(), 'text': str(ins),
                     'bytes': ''.join('%02x' % (b & 0xff) for b in ins.getBytes())})
        at = ins.getMaxAddress().add(1)
    f = program.getFunctionManager().getFunctionContaining(start)
    return {'start': '0x%x' % start.getOffset(), 'function': ('0x%x' % f.getEntryPoint().getOffset()) if f else None,
            'instructions': rows, 'scope': 'Ghidra listing; undisassembled bytes stop the list'}


def run():
    args = getScriptArgs()
    if len(args) not in (1, 2):
        raise ValueError('disasm.py ADDRESS [COUNT=24]')
    count = int(args[1]) if len(args) == 2 else 24
    if not 1 <= count <= 200:
        raise ValueError('COUNT is 1..200')
    return query(currentProgram, toAddr(int(args[0], 0)), count)


if __name__ == '__main__':
    try:
        result = run()
    except Exception as e:
        result = {'error': str(e)}
    print('OM5_QUERY ' + json.dumps(result, sort_keys=True))
