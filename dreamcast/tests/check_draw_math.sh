#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?source the matching SDK first}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/draw-math-XXXXXXXX)
echo "$out"
# Keep the independent quarter-table implementation only in the test ELF.
sh-elf-gcc -ml -m4-single -std=gnu17 -Os -ffreestanding -ffp-contract=off \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -DRhMath_SinI=ref_sin_i -DRhMath_CosI=ref_cos_i -DRhMath_Sin=ref_sin -DRhMath_Cos=ref_cos \
    -Iinclude -Isrc -c src/render/rhmath.c -o "$out/reference.o"
sh-elf-gcc -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -Os -DNDEBUG \
    -ffreestanding -ffp-contract=off -fno-strict-aliasing -fwrapv \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_SHZ_TRIG \
    -DDOTR_DC_SHZ_GEOMETRY -Iinclude -Isrc -Idreamcast/math -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/draw_math.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c \
    src/render/rhgeom.c src/render/dotr_model_pose.c dreamcast/math/model_point.c dreamcast/math/model_strip.c \
    src/render/dotr_model_motion.c dreamcast/math/model_palette.c "$out/reference.o" \
    -lm -lc -lgcc -o "$out/check.elf"
sh-elf-gdb -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *draw_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u line=%u\n", *(unsigned *)&cases, *(unsigned *)&failures, *(unsigned *)&first_line' \
    >"$out/run.log" 2>&1
tail -1 "$out/run.log"
grep -qx 'cases=243251 failures=0 line=0' "$out/run.log"
