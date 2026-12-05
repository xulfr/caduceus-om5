#!/bin/sh
# Build the OMKit spike (spike/omkit/README.md): OMKit at the pinned commit with this spike's patches, its core, and the
# CADPMTO module kept here, then a card folder. Nothing here builds firmware for a camera; the card is for OM-Emu.
#
#   sh spike/omkit/build.sh OUT        (needs git, make, the MN10300 toolchain at ~/opt/mn10300 or TC=...)
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$(mkdir -p "$1" && cd "$1" && pwd)
PIN=$(cat "$HERE/OMKIT_PIN")
TCARG=${TC:+TC=$TC}

if [ ! -d "$OUT/OMKit/.git" ]; then
    git clone -q https://github.com/necrostaz/omkit "$OUT/OMKit"
fi
cd "$OUT/OMKit"
git checkout -q --detach "$PIN"
git -c user.name=spike -c user.email=spike@localhost am -q "$HERE"/patches/*.patch
echo "OMKit $(git rev-parse --short HEAD) (pin $PIN + $(ls "$HERE"/patches/*.patch | wc -l) patch(es))"

make -s BUILD=release BUILD_ID=spike $TCARG
make -s -C src/modules MOD=cadpmto MODDIR="$HERE/modules/cadpmto" VERSION=0.1 OUT="$OUT/modules" $TCARG

for variant in on off; do
    card="$OUT/card-$variant/OMKIT"
    rm -rf "$OUT/card-$variant"
    mkdir -p "$card/MODULES"
    cp build/CORE.BIN "$card/CORE.BIN"
    cp "$OUT/modules/CADPMTO.OMM" "$card/MODULES/CADPMTO.OMM"
    printf '[core]\nlog = on\nlog_level = info\n\n[optics]\nlayer = off\n\n[modules]\nenabled = on\nCADPMTO = %s\n\n[CADPMTO]\ntimeout = 30\n' "$variant" \
        > "$card/OMKIT.INI"
done
cd "$OUT" && sha256sum card-on/OMKIT/CORE.BIN card-on/OMKIT/MODULES/CADPMTO.OMM
