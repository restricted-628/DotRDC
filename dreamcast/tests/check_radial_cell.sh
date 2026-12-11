#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/radial-cell-XXXXXX)
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -ffp-contract=off -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
"$cc" "$@" -c src/effect_lib/lk.c -o "$out/lk.o"
for n in 513 613; do
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_C${n}_NATIVE -I"$out" -c dreamcast/tests/radial_cell.c -o "$out/check.o"
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/check.o" "$out/lk.o" -lc -lgcc -o "$out/check.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
        -ex load -ex 'break *main' -ex 'break *dotr_radial_result' -ex run \
        -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "checks=%u errors=%u\n", *(unsigned int*)&checks, *(unsigned int*)&errors' >"$out/$n.log" 2>&1
    grep -E '^checks=[1-9][0-9]* errors=0$' "$out/$n.log"
done
