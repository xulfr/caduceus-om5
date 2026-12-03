"""Shared by the emulator tests: the card file OM5MOD/CADUCEUS.BIN of the base build under test, and its symbols.

Since the card-only loader (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md) every hook, UI word and code body comes
from the card file (tools/mkcardblock.py --build BUILD writes BUILD/card/OM5MOD/CADUCEUS.BIN and
BUILD/assembly/card/patch.elf). tools/dev/sess.mjs starts the base's loader on BUILD/decoded/0100.bin and writes the
build's card file to the emulated card unless the --card folder has its own. card_for gives a folder with the card file
and, since dev14 turns the GPU drawings on without OM5MOD/GPU.TXT, GPU.TXT '0': these tests read the CPU drawings
(OM-Emu writes no frame while the GPU background is on)."""
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import mkcardblock  # noqa: E402


def card_file(build):
    """BUILD/card/OM5MOD/CADUCEUS.BIN, made once per build."""
    build = Path(build).resolve()
    block = build / 'card' / 'OM5MOD' / 'CADUCEUS.BIN'
    if not block.is_file():
        mkcardblock.build(build)
    return block


def card_for(build, out):
    """out/card with OM5MOD/CADUCEUS.BIN for build and GPU.TXT '0' (made once per out folder)."""
    card = Path(out).resolve() / 'card'
    block = card / 'OM5MOD' / 'CADUCEUS.BIN'
    if not block.is_file():
        block.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(card_file(build), block)
        (block.parent / 'GPU.TXT').write_text('0')
    return card


def card_elf(build):
    """The card's linked image (its symbols: the hook bodies, the card block)."""
    card_file(build)
    return Path(build).resolve() / 'assembly' / 'card' / 'patch.elf'


def symbol(build, name):
    """A card symbol's address."""
    out = subprocess.run(['mn10300-elf-nm', str(card_elf(build))], capture_output=True, text=True, check=True).stdout
    return next(int(line.split()[0], 16) for line in out.splitlines() if line.split()[-1] == name)


def card_stage(build, stage):
    """The camera-stage card file `stage` (1 empty table, 2 data entries, 3 + the UI hooks: mkcardblock.stage_file)
    for build's full card file, as bytes."""
    import json
    names = [e['name'] for e in json.loads((Path(build).resolve() / 'card.json').read_text())['entries']]
    if stage in mkcardblock.DIAG_STAGES:
        return mkcardblock.diag_file(card_file(build).read_bytes(), names, stage)
    return mkcardblock.stage_file(card_file(build).read_bytes(), names, stage)
