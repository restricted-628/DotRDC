#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/overlay-texture-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
"$cc" "$@" -c src/render/exprim.c -o "$out/exprim.o"
"$cc" "$@" -c src/effect_lib/shfx.c -o "$out/shfx.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/overlay_texture.c -o "$out/overlay.o"
"${cc%gcc}nm" -u "$out/overlay.o" | grep -w _ExAssignTexture
"${cc%gcc}nm" -u "$out/overlay.o" | grep -w _ExAssignAlpha
"${cc%gcc}nm" -u "$out/overlay.o" | grep -w _ExAssignClamp
"${cc%gcc}nm" -u "$out/overlay.o" | grep -w _ExGetMyOT
"${cc%gcc}nm" -u "$out/overlay.o" | grep -w _ShFx_GetTexWidth
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/overlay.o" "$out/exprim.o" "$out/shfx.o" -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_texture_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=290 failures=0' "$out/run.log"

# The particle update uses the same address representation, but runs the
# actual resident three-lane arithmetic before the primitive is rendered.
"$cc" "$@" -c src/effect_lib/lk.c -o "$out/lk.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c dreamcast/tests/particle_vectors.c -o "$out/vectors.o"
for entry in _LkAddVector _LkMulVector _LkIncrVec; do
    "${cc%gcc}nm" -u "$out/vectors.o" | grep -w "$entry"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/vectors.o" "$out/lk.o" -lc -lgcc -o "$out/vectors.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/vectors.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_vector_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/vectors.log" 2>&1
grep -Fx 'cases=182 failures=0' "$out/vectors.log"
