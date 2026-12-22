#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/vector-length-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -ffunction-sections -fdata-sections -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
case "${DOTR_LENGTH_SCOPE:-entry}" in
    entry) "$cc" "$@" -include common.h -x c -c src/render/rhgeom_vector_length.inc -o "$out/geom.o" ;;
    resident) "$cc" "$@" -c src/render/rhgeom.c -o "$out/geom.o" ;;
    *) exit 2 ;;
esac
"$cc" "$@" -c src/sdk/dreamcast/numeric.c -o "$out/numeric.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/vector_length.c -o "$out/test.o"
"${cc%gcc}nm" -u "$out/test.o" | grep -w _RhGeom_GetVectorScalor
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/test.o" "$out/geom.o" "$out/numeric.o" -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_length_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=54 failures=0' "$out/run.log"
