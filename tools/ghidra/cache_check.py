# Report the identity and size of a saved project so cache.py can validate it.
# Run with -readOnly -noanalysis. Prints one OM5_CACHE_CHECK JSON line.
# @category OM5
import json


def run():
    program = currentProgram
    memory = program.getMemory()
    println('OM5_CACHE_CHECK ' + json.dumps({
        'executable_sha256': program.getExecutableSHA256(),
        'language': str(program.getLanguageID()),
        'function_count': program.getFunctionManager().getFunctionCount(),
        'instruction_count': program.getListing().getNumInstructions(),
        'block_count': len(memory.getBlocks()),
        'symbol_count': program.getSymbolTable().getNumSymbols(),
    }, sort_keys=True))


if __name__ == '__main__':
    run()
