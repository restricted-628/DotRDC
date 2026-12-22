#!/bin/sh
# Compare the actual fixed member's two spot branches with the resident
# trigonometry, projection and SH-4 encoders. No PVR device required.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?use the selected KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/b540-spot-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -ffp-contract=off -fno-strict-aliasing -D_arch_dreamcast -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -Iinclude -Isrc -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -I"$out" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for src in dreamcast/tests/b540_spot_native.c dreamcast/graphics/battle_spot.c src/render/ex3d.c \
           src/render/rhgeom.c src/render/rhmath.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/b540_spot_member.c -o "$out/original.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_B540_NATIVE_SPOT -c dreamcast/tests/b540_spot_member.c -o "$out/native.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _native_spot "$out/native.o" -o "$out/native.root"
# The test adapter copies its 16-word caller matrix into a member camera.
test "$("${cc%gcc}nm" -u "$out/native.root" | awk '$NF!="_memcpy" {print $NF}')" = _dotr_b540_record_spot
"$cc" "$@" -std=gnu23 -DNDEBUG -c "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_prim.c" -o "$out/pvr_prim.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_b540_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u errors=%u full=%u partial=%u hidden=%u\n", *(unsigned int*)&checks, *(unsigned int*)&errors, *(unsigned int*)&full, *(unsigned int*)&partial, *(unsigned int*)&hidden' >"$out/run.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 full=[1-9][0-9]* partial=[1-9][0-9]* hidden=[1-9][0-9]*$' "$out/run.log"
