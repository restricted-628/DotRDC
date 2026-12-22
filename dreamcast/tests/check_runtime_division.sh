#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/division-XXXXXX)
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -ffunction-sections -fdata-sections -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
"$cc" "$@" -c src/sdk/dreamcast/numeric.c -o "$out/resident.o"
"$cc" "$@" -c dreamcast/tests/runtime_division.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/test.o" "$out/resident.o" -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_division_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=224 failures=0' "$out/run.log"

# Check the actual signed return and the full-width axis via an overlay call.
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
"$cc" "$@" -c src/effect_lib/objlib.c -o "$out/objlib.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/overlay_numeric.c -o "$out/numeric.o"
"${cc%gcc}nm" -u "$out/numeric.o" | grep -w _XYZ_POS_4
"${cc%gcc}nm" -u "$out/numeric.o" | grep -w _dotr_f2i_sat
"${cc%gcc}nm" -u "$out/numeric.o" | grep -w _dotr_f2u_sat
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/numeric.o" "$out/objlib.o" "$out/resident.o" -lc -lgcc -o "$out/numeric.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/numeric.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_numeric_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/numeric.log" 2>&1
grep -Fx 'cases=3606 failures=0' "$out/numeric.log"
