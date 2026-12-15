"""Assemble a whole OMKIT card folder as a ZIP for a camera trial: the core, the camera card's modules, LOOKS.BIN,
STUDIO.BIN, an OMKIT.INI with [CADCOLOR] studio set, the trial note and SHA256SUMS.txt.

    python3 tools/profile-studio/pack-card.py OUT/card-camera card.zip [--studio on|off] [--debug-core CORE.BIN]

OUT is an omkit/build.py output. Every built file must match omkit/expected.json. --debug-core swaps in the
debug core (OUT/OMKit/build/debug/CORE.BIN; it must match the manifest's CORE-DEBUG.BIN) and sets
[core] log_level = debug and [debug] enabled = on (the RAM log that outlives a restart). Card files only: nothing is flashed."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument("card", type=Path, help="omkit/build.py OUT/card-camera")
parser.add_argument("output", type=Path)
parser.add_argument("--studio", choices=("on", "off"), default="on")
parser.add_argument("--debug-core", type=Path, help="a debug CORE.BIN instead of the release one")
parser.add_argument("--settle-ms", type=int, default=0,
                    help="[CADCOLOR] settle_ms (bug-hunt test: tables held after Studio changes the mode); 0 leaves it out")
parser.add_argument("--note", type=Path, default=root / "docs/CAMERA-DAY-CHECKLIST.md",
                    help="packed as CAMERA-TRIAL.md")
args = parser.parse_args()

manifest = json.loads((root / "omkit/expected.json").read_text())["files"]
omkit = args.card / "OMKIT"
files = {}
for path in sorted(omkit.rglob("*")):
    if not path.is_file() or path.name == "OMKIT.INI":
        continue
    name = path.relative_to(args.card).as_posix()
    data = path.read_bytes()
    if path.suffix in (".BIN", ".OMM") and path.name in manifest:
        want = manifest[path.name]
        if len(data) != want["size"] or sha256(data).hexdigest() != want["sha256"]:
            parser.error(f"{name} does not match omkit/expected.json")
    files[name] = data
for need in ("OMKIT/CORE.BIN", "OMKIT/CADCOLOR/LOOKS.BIN"):
    if need not in files:
        parser.error(f"{need} missing from {args.card}")
modules = sorted(n for n in files if n.startswith("OMKIT/MODULES/"))
if len(modules) != 4:                       # CREATPRF, CADPMTO, CADCOLOR, CADWB (CADND off, round 28)
    parser.error(f"expected the camera card's four modules, found {modules}")

ini = (omkit / "OMKIT.INI").read_text()
if args.debug_core:
    files["OMKIT/CORE.BIN"] = args.debug_core.read_bytes()
    want = manifest["CORE-DEBUG.BIN"]
    if len(files["OMKIT/CORE.BIN"]) != want["size"] or sha256(files["OMKIT/CORE.BIN"]).hexdigest() != want["sha256"]:
        parser.error(f"{args.debug_core} does not match CORE-DEBUG.BIN in omkit/expected.json")
    if "log_level = info" not in ini:
        parser.error("OMKIT.INI has no [core] log_level = info to make debug")
    ini = ini.replace("log_level = info", "log_level = debug", 1)
    if "[debug]" in ini:
        parser.error("OMKIT.INI already has a [debug] section: set it there by hand")
    # The debug service's RAM log (core/debug.c, dring.c): it outlives a restart, and the next power-on logs the run
    # before ("debug: the run before ... did NOT end with a power-off", its last line, the core task's last place).
    # The restarts with no log line (R4-12, Stabilise) need exactly this; without enabled it was never kept
    ini = ini.rstrip("\n") + (
        "\n\n[debug]\n"
        "; a RAM log that outlives a restart: the next start logs the run before (debug core only)\n"
        "enabled = on\n"
        "; R5-7 (core 0046-0048): log - each touch gesture logged (held back over Studio by [core] touch = hold,\n"
        "; the default; [core] touch = pass gives every touch to the camera)\n"
        "touch = log\n")
    print(f"debug core {sha256(files['OMKIT/CORE.BIN']).hexdigest()}  {args.debug_core}")
if "[CADCOLOR]" in ini:
    parser.error("OMKIT.INI already has a [CADCOLOR] section: set studio there by hand")
ini = ini.rstrip("\n") + (
    "\n\n[CADCOLOR]\n"
    "; on: Studio, full screen (core API 30, patch 0013). off leaves Studio out: no key or entry handler, no\n"
    "; drawing buffer, no library read; the recipes last applied keep applying from CURRENT.DAT\n"
    f"studio = {args.studio}\n"
    "; on: Soft Focus, Blur and Star Light offered in the Studio's Effects (tests: Soft Focus and Blur in Live View\n"
    "; only; a Star Light photo can hang the card write)\n"
    "art_effects = off\n")
if args.debug_core:
    # round 19's crash (a tool page, an OK or INFO press, the screen down 10 ms later): each Studio key and where it was
    ini += ("; debug card: each Studio key, its page and control, to the log (WARN lines \"trace:\")\n"
            "trace = on\n")
if args.settle_ms:
    ini += ("; bug hunt: Studio's colour tables wait this many ms after Studio changes the picture mode (0-5000, 0 off)\n"
            f"settle_ms = {args.settle_ms}\n")
files["OMKIT/OMKIT.INI"] = ini.replace("\r\n", "\n").replace("\n", "\r\n").encode()
files["OMKIT/CADCOLOR/STUDIO.BIN"] = (root / "releases/v0.4.0-dev3/LOOKS.BIN").read_bytes()
files["CAMERA-TRIAL.md"] = args.note.read_bytes()
files["SHA256SUMS.txt"] = "".join(f"{sha256(data).hexdigest()}  {name}\n" for name, data in sorted(files.items())).encode()

with ZipFile(args.output, "w", compression=ZIP_DEFLATED) as archive:
    for name, data in sorted(files.items()):
        archive.writestr(name, data)
with ZipFile(args.output) as archive:
    for name, data in files.items():
        if archive.read(name) != data:
            raise ValueError(f"archive verification failed for {name}")
print(f"{args.output}: {len(files)} files")
print(files["SHA256SUMS.txt"].decode(), end="")
