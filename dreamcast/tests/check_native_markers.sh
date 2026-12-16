#!/bin/sh
# Run with the same KOS and SH4ZAM headers as the selected Practice build.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?set KOS_BASE to the selected SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
headers=${2:-"$KOS_BASE/addons/libsh4zam/upstream/include"}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/marker-triangles-XXXXXX)
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -ffp-contract=off -fno-strict-aliasing -D_arch_dreamcast -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -Iinclude -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -I"$KOS_BASE/include" \
    -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -isystem "$headers"
for source in dreamcast/tests/marker_native.c dreamcast/graphics/practice_marker.c src/sdk/dreamcast/vu0_vectors.c; do
    "$cc" "$@" -c "$source" -o "$out/$(basename "$source" .c).o"
done
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
# Compile the same static M entry as the generated member wrapper.
"$cc" "$@" -Isrc -I"$out" -DDOTR_DREAMCAST_MODULE -DDOTR_M000_NATIVE \
    -c dreamcast/tests/m000_marker_member.c -o "$out/m000.o"
for n in 606 607 608; do
    "$cc" "$@" -Isrc -I"$out" -DDOTR_DREAMCAST_MODULE -DDOTR_C${n}_NATIVE -c "src/mod/c$n.c" -o "$out/c$n.o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_marker_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u errors=%u\n", *(unsigned int*)&checks, *(unsigned int*)&errors' >"$out/test.log" 2>&1
grep -Ex 'checks=[1-9][0-9]* errors=0' "$out/test.log"
