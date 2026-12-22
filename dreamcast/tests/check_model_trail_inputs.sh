#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
: "${KOS_BASE:?point KOS_BASE at the selected SDK}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/trail-inputs-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -ffreestanding -fno-strict-aliasing \
    -ffp-contract=off -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -Iinclude -Isrc -I"$out"
"$cc" "$@" -O0 -c src/battle/szmodel.c -o "$out/game.o"
set -- "$@" -D_arch_dreamcast -Os -Idreamcast/math -Idreamcast/graphics -Idreamcast/storage \
    -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for unit in dreamcast/graphics/practice_model_draw.c dreamcast/math/model_vertex.c dreamcast/math/model_point.c \
    src/render/dotr_model_material.c src/render/dotr_model_motion.c dreamcast/tests/overlay_sim_assert.c \
    dreamcast/tests/model_trail_inputs.c; do
    "$cc" "$@" -c "$unit" -o "$out/$(basename "$unit" .c).o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_trail_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "checks=%u failures=%u first_line=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures, *(unsigned int*)&first_failure' >"$out/run.log" 2>&1
grep -Fx 'checks=2769 failures=0 first_line=0' "$out/run.log"
