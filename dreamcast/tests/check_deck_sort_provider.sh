#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/deck-sort-XXXXXX)
echo "$out"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -fkeep-static-functions -fdiagnostics-color=never -Werror=return-local-addr -Werror=overflow \
    -DDOTR_DREAMCAST -Iinclude -Isrc -ffunction-sections -fdata-sections
"$cc" "$@" -c src/sdk/dreamcast/game_runtime.c -o "$out/runtime.o"
for f in src/duel/szduel_builddeck.c src/duel/szduel_trade.c dreamcast/tests/deck_sort_provider.c; do
    "$cc" "$@" -DDOTR_DREAMCAST_GAME -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *sort_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=3461 failures=0' "$out/run.log"
