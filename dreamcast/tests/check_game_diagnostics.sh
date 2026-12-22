#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/game-diagnostics-XXXXXX)
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -fno-strict-aliasing -ffunction-sections -fdata-sections -DDOTR_DREAMCAST \
    -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for src in src/sdk/dreamcast/file_strings.c src/sdk/dreamcast/game_runtime.c \
    src/sdk/dreamcast/numeric.c src/effect_lib/objlib.c dreamcast/tests/game_diagnostics.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap,vprintf \
    "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_diagnostics_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' \
    >"$out/run.log" 2>&1
grep -Fx 'checks=16 failures=0' "$out/run.log"
