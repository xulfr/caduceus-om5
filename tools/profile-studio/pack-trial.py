"""Assemble the two SD files and instructions for the standalone-profile trial."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("module", type=Path, help="compiled CADCOLOR.OMM")
parser.add_argument("output", type=Path)
args = parser.parse_args()
module = args.module.read_bytes()
expected = json.loads((root / "omkit/expected.json").read_text())["files"]["CADCOLOR.OMM"]
if len(module) != expected["size"] or sha256(module).hexdigest() != expected["sha256"]:
    parser.error("CADCOLOR.OMM does not match the branch manifest")
files = {
    "OMKIT/MODULES/CADCOLOR.OMM": module,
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
