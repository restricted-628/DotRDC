#!/bin/sh
# Use the actual sectioned game objects and the generated resident provider.
set -eu
cd "$(dirname "$0")/../.."
build=${1:?sectioned game build}
cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/resident-scratch-XXXXXX)
echo "$out"
"$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc \
    -c dreamcast/tests/resident_scratch.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/test.o" "$build/resident_data.o" "$build/src/render/rhvu1mac.o" \
    "$build/src/render/rhgeom.o" "$build/src/render/rhmem.o" \
    "$build/src/render/ex3d_clip.o" "$build/src/render/rhview.o" "$build/src/sdk/lgcc.o" \
    "$build/src/sdk/dreamcast/file_strings.o" -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *scratch_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'checks=111 failures=0' "$out/run.log"
