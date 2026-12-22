#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/viewport-XXXXXXXX)
echo "$out"
for src in dreamcast/tests/native_viewport.c dreamcast/graphics/retained_model_draw.c \
           src/render/rhgeom.c src/render/dotr_model_alpha.c; do
    "$cc" -ml -m4-single -std=gnu17 -Os -ffp-contract=off -ffreestanding \
        -ffunction-sections -fdata-sections -fno-strict-aliasing \
        -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc \
        -Idreamcast/math -Idreamcast/graphics -isystem "$KOS_BASE/addons/include" \
        -c "$src" -o "$out/$(basename "$src").o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *viewport_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Ex 'checks=[1-9][0-9]+ failures=0' "$out/run.log"
