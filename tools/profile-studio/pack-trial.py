"""Assemble the SD files and instructions for the standalone-profile trial.

CADCOLOR 0.6 needs core API 32 (patch 0012), so the trial carries the branch's CORE.BIN beside the module. Both are
card files under OMKIT/; nothing here is flashed. Each must match omkit/expected.json."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("core", type=Path, help="compiled CORE.BIN (omkit/build.py OUT/card-*/OMKIT/CORE.BIN)")
parser.add_argument("module", type=Path, help="compiled CADCOLOR.OMM")
parser.add_argument("output", type=Path)
args = parser.parse_args()
manifest = json.loads((root / "omkit/expected.json").read_text())["files"]
built = {"CORE.BIN": args.core.read_bytes(), "CADCOLOR.OMM": args.module.read_bytes()}
for name, data in built.items():
    if len(data) != manifest[name]["size"] or sha256(data).hexdigest() != manifest[name]["sha256"]:
        parser.error(f"{name} does not match the branch manifest")
files = {
    "OMKIT/CORE.BIN": built["CORE.BIN"],
    "OMKIT/MODULES/CADCOLOR.OMM": built["CADCOLOR.OMM"],
    "OMKIT/CADCOLOR/STUDIO.BIN": (root / "releases/v0.4.0-dev3/LOOKS.BIN").read_bytes(),
    "CAMERA-TRIAL.md": Path(__file__).with_name("CAMERA-TRIAL.md").read_bytes(),
}
files["SHA256SUMS.txt"] = "".join(
    f"{sha256(data).hexdigest()}  {name}\n" for name, data in files.items()
).encode()
with ZipFile(args.output, "w", compression=ZIP_DEFLATED) as archive:
    for name, data in files.items():
        archive.writestr(name, data)
with ZipFile(args.output) as archive:
    for name, data in files.items():
        if archive.read(name) != data:
            raise ValueError(f"trial archive verification failed for {name}")
