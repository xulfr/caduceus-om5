# Bytes of the program's memory from ADDRESS, as hex (research of ROM tables; never committed as firmware data).
# read_bytes.py ADDRESS [COUNT=256] - at most 4096
# @category OM5
import sys
sys.dont_write_bytecode = True
import json


def run():
    args = getScriptArgs()
    if len(args) not in (1, 2):
        raise ValueError('read_bytes.py ADDRESS [COUNT=256]')
    count = int(args[1], 0) if len(args) == 2 else 256
    if not 1 <= count <= 4096:
        raise ValueError('COUNT is 1..4096')
    at = toAddr(int(args[0], 0))
    data = getBytes(at, count)
    return {'start': '0x%x' % at.getOffset(), 'count': count, 'hex': ''.join('%02x' % (b & 0xff) for b in data)}


if __name__ == '__main__':
    try:
        result = run()
    except Exception as e:
        result = {'error': str(e)}
    print('OM5_QUERY ' + json.dumps(result, sort_keys=True))
