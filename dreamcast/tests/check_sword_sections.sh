#!/bin/sh
# Compare the original and shared-station B540 sword producers on SH-4.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?use the selected KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/sword-sections-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -ffp-contract=off -fno-strict-aliasing -D_arch_dreamcast -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -Iinclude -Isrc -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -I"$out" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
"$cc" "$@" -DEx3d_RotTransPers=sword_real_project -c src/render/ex3d.c -o "$out/ex3d.o"
for src in dreamcast/tests/sword_sections_sim.c src/effect_lib/shfx.c src/effect_lib/lk.c \
           src/render/rhgeom.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_COMPARE_ORIGINAL_SWORD -c dreamcast/tests/sword_sections_member.c -o "$out/original.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/sword_sections_member.c -o "$out/native.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *sword_done' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u errors=%u old=%u new=%u\n", *(unsigned int*)&cases, *(unsigned int*)&errors, *(unsigned int*)&old_projections, *(unsigned int*)&new_projections' >"$out/run.log" 2>&1
grep -F ' in sword_done ()' "$out/run.log" >/dev/null
grep -E '^cases=192 errors=0 old=26112 new=10368$' "$out/run.log"
