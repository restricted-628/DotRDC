#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/trade-trunks-XXXXXX); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -fkeep-static-functions -fdiagnostics-color=never -Werror=return-local-addr -Werror=overflow \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for f in "$out/resident.S" src/duel/szduel_trade.c src/system/szdata.c src/render/rhmem.c dreamcast/tests/trade_trunks.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *trade_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=52 failures=0' "$out/run.log"
