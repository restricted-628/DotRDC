#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
scope=${2:-entry}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/model-view-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -ffunction-sections -fdata-sections -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
units="src/game/szview.c src/render/ex3d.c src/sdk/dreamcast/numeric.c"
case "$scope" in
    entry) flags=-DDOTR_OBSERVE_MATRIX; count=97; roll= ;;
    geometry) flags=; count=665; roll="_Ex3d_GetLookMatrixWithRoll _Ex3d_GetSampleZ _LkVec2Mat _SIN_COS_INRAD"; units="$units src/render/rhgeom.c src/render/rhmath.c src/effect_lib/lk.c src/effect_lib/objlib.c" ;;
    *) exit 2 ;;
esac
for src in $units; do "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"; done
if [ "$scope" = geometry ]; then
    headers=${SH4ZAM_HEADERS:-${KOS_BASE:?select KOS Experimental}/addons/libsh4zam/upstream/include}
    "$cc" "$@" -ffp-contract=off -isystem "$headers" -c src/sdk/dreamcast/vu0_vectors.c -o "$out/vectors.o"
fi
for entry in model_slot_color unit_model_color; do
    "$cc" "$@" -include common.h -x c -c "src/battle/$entry.inc" -o "$out/$entry.o"
done
"$cc" "$@" $flags -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/overlay_model_view.c -o "$out/test.o"
for name in _Ex3d_GetLookMatrix _SzEffect_SetModelRgba2 _SzEffect_SetModelRgbaX \
    _SzEffect_GetModelRgba _SzEffect_GetModelRgba2 _SzEffect_GetModelRgbaX _SzModel_GetRgba $roll; do
    "${cc%gcc}nm" -u "$out/test.o" | grep -w "$name"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_model_view_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx "cases=$count failures=0" "$out/run.log"
