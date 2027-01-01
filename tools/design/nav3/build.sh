#!/bin/sh
# Studio's own source as WebAssembly, twice, in one page: build.sh SDK_INCLUDE BEFORE PHOTO.jpg OUT.html
# SDK_INCLUDE: omkit3/build.py's OUT/OMKit/src/sdk/include. BEFORE: the cadcolor folder of the version to compare with (git archive).
# ZIG: a zig 0.15 or later (pip install ziglang: python3 -m ziglang)
set -e
here=$(cd "$(dirname "$0")" && pwd); cad=$here/../../../omkit3; tmp=$(mktemp -d)
one() {
    ${ZIG:-python3 -m ziglang} cc -target wasm32-wasi -mexec-model=reactor -Os -s -std=c99 -w -fno-sanitize=all -I "$1" \
        -I "$cad/ext/caddrv" -I "$cad/ext/cadfind" -I "$2" -I "$2/tests" "$here/demo.c" -o "$3"
}
one "$1" "$cad/modules/cadcolor" "$tmp/now.wasm" & one "$1" "$2" "$tmp/before.wasm" & wait
node "$here/build.cjs" "$tmp/now.wasm" "$tmp/before.wasm" "$3" "$4"
rm -r "$tmp"
