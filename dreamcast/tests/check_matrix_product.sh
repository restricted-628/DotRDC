#!/bin/sh
set -eu
sh4zam_headers=${2:-${SH4ZAM_HEADERS:-${KOS_BASE:+$KOS_BASE/addons/libsh4zam/upstream/include}}}
case "$sh4zam_headers" in
    ""|/*) ;;
    *) sh4zam_headers="$PWD/$sh4zam_headers" ;;
esac
if [ ! -f "$sh4zam_headers/sh4zam/shz_vector.h" ]; then
    printf '%s\n' 'Supply the pinned SH4ZAM include root as the second argument.' >&2
    exit 2
fi
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/matrix-product-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -DDOTR_DC_SHZ_GEOMETRY -DNDEBUG -ffp-contract=off -Iinclude -Isrc
"$cc" "$@" -include common.h -x c -c src/render/matrix_product.inc -o "$out/matrix.o"
"$cc" "$@" -isystem "$sh4zam_headers" -c src/sdk/dreamcast/vu0_vectors.c -o "$out/vu0_vectors.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/matrix_product.c -o "$out/check.o"
"${cc%gcc}nm" -u "$out/check.o" | grep -w _RhGeom_MulMatrixRev
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_matrix_product_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=40 failures=0' "$out/run.log"
