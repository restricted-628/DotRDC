#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?source the matching SDK first}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/draw-math-XXXXXXXX)
echo "$out"
sh-elf-gcc -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -Os -DNDEBUG \
    -ffreestanding -ffp-contract=off -fno-strict-aliasing -fwrapv \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_SHZ_TRIG \
    -Iinclude -Isrc -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/draw_math.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c \
    -lm -lc -lgcc -o "$out/check.elf"
sh-elf-gdb -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *draw_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u line=%u\n", *(unsigned *)&cases, *(unsigned *)&failures, *(unsigned *)&first_line' \
    >"$out/run.log" 2>&1
tail -1 "$out/run.log"
grep -qx 'cases=84490 failures=0 line=0' "$out/run.log"
