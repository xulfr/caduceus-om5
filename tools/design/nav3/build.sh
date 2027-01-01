#!/bin/sh
# Studio's own source as WebAssembly, twice, in one page: build.sh SDK_INCLUDE BEFORE PHOTO.jpg OUT.html
# SDK_INCLUDE: omkit3/build.py's OUT/OMKit/src/sdk/include. BEFORE: the cadcolor folder of the version to compare with (git archive).
# ZIG: a zig 0.15 or later (pip install ziglang: python3 -m ziglang)
set -e
here=$(cd "$(dirname "$0")" && pwd); cad=$here/../../../omkit3; tmp=$(mktemp -d)
# The new version is the module with films.patch over it (a mock-up, not for a card), the other one BEFORE as it is, with all 32 films
new=$tmp/omkit3/modules/cadcolor; mkdir -p "$tmp/omkit3/modules"; cp -r "$cad/modules/cadcolor" "$new"; ln -s "$cad/../firmware" "$tmp/firmware"
patch -s -p4 -d "$new" < "$here/films.patch"
one() {                                     # SDK MODULE OUT FLAGS
    mkdir "$3.t"; cp "$2"/tests/* "$3.t/"; sed -i 's/^#define STUDIO_COPIES .*/#define STUDIO_COPIES 64/' "$3.t"/*.c; sed -i 's/^#define FILMS 3/#define FILMS 32/; s/^static const char \*const film_names\[FILMS\]=.*/static const char *film_names[FILMS];/' "$3.t/test_filmflow.c"
    for h in "$3.t"/*.c "$3.t"/*.h; do sed -i 's|"\.\./|"'"$2"'/|' "$h"; done
    ${ZIG:-python3 -m ziglang} cc -target wasm32-wasi -mexec-model=reactor -Os -s -std=c99 -w -fno-sanitize=all $4 -I "$here" -I "$1" \
        -I "$cad/ext/caddrv" -I "$cad/ext/cadfind" -I "$2" -I "$3.t" "$here/demo.c" -o "$3"
}
one "$1" "$new" "$tmp/now.wasm" -DNEW & one "$1" "$2" "$tmp/before.wasm" & wait
python3 - "$3" "$tmp" <<'PY'                # two saved photos out of the one: baseline, 4:2:2, as the camera writes them (Pillow)
import sys
from PIL import Image, ImageOps
p = Image.open(sys.argv[1]).convert('RGB')
w, h = p.size
for i, q in enumerate((ImageOps.mirror(p), p.crop((w // 5, h // 4, w // 5 + w * 3 // 5, h // 4 + h * 3 // 5)))):
    q.resize((1024, 768), Image.LANCZOS).save(f'{sys.argv[2]}/f{i}.jpg', quality=72, subsampling=1)
PY
node "$here/build.cjs" "$tmp/now.wasm" "$tmp/before.wasm" "$3" "$4" "$tmp/f0.jpg" "$tmp/f1.jpg"
rm -r "$tmp"
