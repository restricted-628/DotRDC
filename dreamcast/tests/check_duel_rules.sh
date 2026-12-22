#!/bin/sh
# Link the full card-rule object group, then run the two selected effect
# routines with controlled renderer and board interfaces.
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/duel-rules-XXXXXX)
printf '%s\n' "$out"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -fno-strict-aliasing -fkeep-static-functions -ffunction-sections -fdata-sections \
    -Werror=return-local-addr -Werror=overflow -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for src in src/rules/*.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
"${cc%gcc}ld" -EL -r "$out"/*.o -o "$out/rules.rel"
"${cc%gcc}nm" -u "$out/rules.rel" >"$out/imports.txt"
"$cc" "$@" -c dreamcast/tests/duel_rule_effects.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/test.o" "$out/ta_effects_1.o" "$out/ta_effects_2.o" -lc -lgcc -o "$out/effects.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/effects.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_rule_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=117 failures=0' "$out/run.log"
