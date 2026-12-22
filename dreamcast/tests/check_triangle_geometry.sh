#!/bin/sh
set -eu
# Pass the include root of the same pinned SH4ZAM used by the resident build.
sh4zam_headers=${2:-}
case "$sh4zam_headers" in
    ""|/*) ;;
    *) sh4zam_headers="$PWD/$sh4zam_headers" ;;
esac
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/triangle-geometry-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
# Most of rhgeom contains unrelated matrix and EE state code. From a clean
# checkout test its actual two preprocessed leaves, not substitute math.
# Set DOTR_GEOMETRY_SCOPE=resident to also compile the entire rhgeom unit.
case "${DOTR_GEOMETRY_SCOPE:-entry}" in
entry)
    "$cc" "$@" -E -P src/render/rhgeom.c -o "$out/rhgeom.i"
    python3 - "$out" <<'PYCODE'
from pathlib import Path
import re, sys
out = Path(sys.argv[1])
source = (out/'rhgeom.i').read_text()
leaves = []
for name in ('RhGeom_NormalizeVector','RhGeom_OuterProduct'):
    pattern = r'^void ' + name + r'\([^;{}]*\)\s*\{.*?^\}'
    (leaf,) = re.findall(pattern,source,re.M|re.S)
    leaves.append(leaf)
(out/'rhgeom_leaves.c').write_text('#include "common.h"\n'+'\n'.join(leaves))
PYCODE
    geom="$out/rhgeom_leaves.c" ;;
resident) geom=src/render/rhgeom.c ;;
*) exit 2 ;;
esac
for unit in src/effect_lib/g.c src/render/ex3d_clip.c "$geom" src/sdk/dreamcast/numeric.c; do
    "$cc" "$@" -c "$unit" -o "$out/$(basename "$unit" .c).o"
done
if [ -n "$sh4zam_headers" ]; then
    "$cc" "$@" -isystem "$sh4zam_headers" -c src/sdk/dreamcast/vu0_vectors.c -o "$out/vu0_vectors.o"
else
    "$cc" "$@" -c src/sdk/dreamcast/vu0_vectors.c -o "$out/vu0_vectors.o"
fi
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/triangle_geometry.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lm -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_triangle_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'checks=28 failures=0' "$out/run.log"
