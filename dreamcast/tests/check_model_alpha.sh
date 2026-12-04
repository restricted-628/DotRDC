#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
elf=${2:-};disc=${3:-}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/model-alpha-XXXXXX)
echo "$out"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
extra=
if [ -n "$elf" ]; then
    python3 -B dreamcast/tests/model_alpha_asset.py "$elf" "$disc" "$out"
    extra="src/render/rhmodel.c $out/model.S"
    set -- "$@" -DDOTR_ALPHA_RETAIL -I"$out"
fi
for f in src/render/rhmodelcpu.c src/render/rhmem.c src/render/ex3d.c dreamcast/tests/model_alpha.c $extra; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/sim.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/sim.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_model_alpha_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/sim.log" 2>&1
grep -Ex 'cases=[1-9][0-9]+ failures=0' "$out/sim.log"
