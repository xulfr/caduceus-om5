# Replay the annotation journal (names, labels, comments, extra functions)
# onto the saved project. Idempotent; run with -noanalysis (not -readOnly).
# Usage: -postScript apply_annotations.py JOURNAL.json
# @category OM5
import json
import re

NAME = re.compile(r'^[A-Za-z_][\w.]*$')
COMMENTS = ('plate', 'pre', 'post', 'eol', 'repeatable')


def comment_type(kind):
    from ghidra.program.model.listing import CodeUnit
    return {'plate': CodeUnit.PLATE_COMMENT, 'pre': CodeUnit.PRE_COMMENT,
            'post': CodeUnit.POST_COMMENT, 'eol': CodeUnit.EOL_COMMENT,
            'repeatable': CodeUnit.REPEATABLE_COMMENT}[kind]


def apply_entry(entry):
    from ghidra.program.model.symbol import SourceType
    address = toAddr(int(entry['address'], 0))
    if not currentProgram.getMemory().contains(address):
        raise ValueError('outside mapped memory: ' + entry['address'])
    kind = entry['kind']
    if kind == 'function':
        name = entry['name']
        if not NAME.match(name):
            raise ValueError('invalid name: ' + name)
        owner = getFunctionContaining(address)
        if owner is not None and owner.getEntryPoint() != address:
            raise ValueError('inside another function: ' + entry['address'])
        if getInstructionAt(address) is None and not disassemble(address):
            raise ValueError('disassembly failed: ' + entry['address'])
        function = getFunctionAt(address) or createFunction(address, name)
        if function is None:
            raise ValueError('function creation failed: ' + entry['address'])
        if function.getName() != name:
            function.setName(name, SourceType.USER_DEFINED)
    elif kind == 'label':
        name = entry['name']
        if not NAME.match(name):
            raise ValueError('invalid name: ' + name)
        table = currentProgram.getSymbolTable()
        if not any(s.getName() == name for s in table.getSymbols(address)):
            symbol = table.createLabel(address, name, SourceType.USER_DEFINED)
            symbol.setPrimary()
    elif kind in COMMENTS:
        listing = currentProgram.getListing()
        if listing.getComment(comment_type(kind), address) != entry['text']:
            listing.setComment(address, comment_type(kind), entry['text'])
    else:
        raise ValueError('unknown annotation kind: ' + kind)


def run():
    args = getScriptArgs()
    if len(args) != 1:
        raise ValueError('apply_annotations.py JOURNAL.json')
    with open(args[0], 'r') as handle:
        journal = json.load(handle)
    applied, failed = 0, []
    for entry in journal.get('entries', []):
        try:
            apply_entry(entry)
            applied += 1
        except Exception as exc:  # report every bad entry, keep the good ones
            failed.append({'address': entry.get('address'), 'kind': entry.get('kind'), 'error': str(exc)})
    println('OM5_ANNOTATIONS ' + json.dumps({'applied': applied, 'failed': failed,
                                             'function_count': currentProgram.getFunctionManager().getFunctionCount()}))


if __name__ == '__main__':
    run()
