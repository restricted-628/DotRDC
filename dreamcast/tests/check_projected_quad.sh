#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/projected-quad-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for src in src/render/ex3d.c src/render/exprim.c src/render/rhgeom.c src/sdk/dreamcast/numeric.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
sh4zam_headers=${SH4ZAM_HEADERS:-${KOS_BASE:+$KOS_BASE/addons/libsh4zam/upstream/include}}
if [ ! -f "$sh4zam_headers/sh4zam/shz_vector.h" ]; then
    printf '%s\n' 'Set SH4ZAM_HEADERS to the pinned SH4ZAM include root.' >&2
    exit 2
fi
"$cc" "$@" -isystem "$sh4zam_headers" -c src/sdk/dreamcast/vu0_vectors.c -o "$out/vu0_vectors.o"
"$cc" "$@" -include common.h -x c -c src/effect_lib/projected_quad.inc -o "$out/quad.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/projected_quad.c -o "$out/check.o"
for name in _PAINT_PIRM_G4 _PAINT_PIRM_GT4 _PAINT_PIRM_LG2 _ExSortPrim_Pipe; do "${cc%gcc}nm" -u "$out/check.o" | grep -w "$name"; done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_projection_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=60 failures=0' "$out/run.log"
