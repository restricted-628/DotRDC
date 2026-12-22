#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
python3 -B dreamcast/tests/iw_scattered_original.py "${2:-assets/modules}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/iw-scattered-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
for src in src/render/ex3d.c src/render/exprim.c src/render/rhgeom.c src/render/rhmath.c src/effect_lib/objlib.c src/sdk/dreamcast/numeric.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/iw_scattered_circle.c -o "$out/check.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *iw_scattered_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u packets=%u first_line=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&packets, *(unsigned int*)&first_line, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep '^cases=' "$out/run.log"
grep -Eq '^cases=5 packets=[1-9][0-9]+ first_line=0 failures=0$' "$out/run.log"
