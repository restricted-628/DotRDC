#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?set the selected KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/field-glow-XXXXXX)
python3 -B -c 'from pathlib import Path;import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(), Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -ffp-contract=off -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -D_arch_dreamcast -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -Idreamcast/math -Idreamcast/storage -Iinclude -Isrc -Idreamcast/graphics -I"$out" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for f in src/effect_lib/objlib.c src/render/ex3d.c src/render/rhgeom.c src/render/rhmath.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c dreamcast/graphics/practice_field_glow.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f" .c).o"
done
"$cc" "$@" -c dreamcast/tests/field_glow_compare.c -o "$out/test.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/field_glow_member.c -o "$out/ref.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_C502_NATIVE -c dreamcast/tests/field_glow_member.c -o "$out/native.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _native_frame -u _native_flash "$out/native.o" -o "$out/root"
test "$("${cc%gcc}nm" -u "$out/root" | awk '{print $NF}' | sort | tr '\n' ' ')" = '_dotr_practice_field_glow_flash _dotr_practice_field_glow_frame '
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load -ex 'break *main' -ex 'break *glow_result' -ex run -ex 'set $r15=0xf0000' -ex continue -ex 'printf "checks=%u errors=%u full=%u clipped=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&full,*(unsigned*)&clipped' >"$out/test.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 full=[1-9][0-9]* clipped=[1-9][0-9]*$' "$out/test.log"
