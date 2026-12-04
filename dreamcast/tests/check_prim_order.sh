#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/prim-order-XXXXXX); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B dreamcast/screen_data.py "$elf" "$out/screen.S"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for f in src/render/exprim.c src/render/rhmem.c src/render/rhbase.c src/render/rhgeom.c dreamcast/tests/prim_order.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f").o"
done
for f in "$out/resident.S" "$out/screen.S"; do "$cc" -ml -m4-single -c "$f" -o "$f.o"; done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *prim_order_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first_bad=%u\n", *(unsigned*)&checks, *(unsigned*)&failures, *(unsigned*)&first_bad' >"$out/run.log" 2>&1
grep -Fx 'checks=8677 failures=0 first_bad=0' "$out/run.log"
