#!/bin/sh
# Compile all controllers; exercise selected routines with a controlled board.
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/resident-ai-XXXXXX)
printf '%s\n' "$out"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -fno-strict-aliasing -fkeep-static-functions -ffunction-sections -fdata-sections \
    -Werror=return-local-addr -Werror=overflow -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for src in src/ai/*.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
"${cc%gcc}ld" -EL -r "$out"/*.o -o "$out/controllers.rel"
"${cc%gcc}nm" -u "$out/controllers.rel" >"$out/imports.txt"
if grep -E '(_TaLogic_.*_b|_func_[[:xdigit:]]{8}_(b(_2)?|277160|10f290)|_func_002792C0)$' "$out/imports.txt"; then
    echo 'unbound legacy AI entry point' >&2
    exit 1
fi
"$cc" "$@" -c dreamcast/tests/duel_ai.c -o "$out/fixture.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/fixture.o" "$out/talogic.o" "$out/joey.o" "$out/mai.o" -lc -lgcc -o "$out/fixture.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/fixture.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_ai_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=1046 failures=0' "$out/run.log"

providers=
for src in src/rules/ta_util.c src/duel/szduel_board.c src/duel/szduel_unit.c \
        src/duel/szduel_map.c src/duel/szduel_state.c; do
    obj="$out/$(basename "$src" .c).o"
    "$cc" "$@" -c "$src" -o "$obj"
    providers="$providers $obj"
done
"${cc%gcc}ld" -EL -r "$out/controllers.rel" $providers -o "$out/board-ai.rel"
"${cc%gcc}nm" -u "$out/board-ai.rel" >"$out/board-imports.txt"
"$cc" "$@" -c dreamcast/tests/duel_ai_board.c -o "$out/board-fixture.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/board-fixture.o" "$out/joey.o" "$out/jasper_dice.o" $providers -lc -lgcc -o "$out/board.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/board.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_board_ai_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/board.log" 2>&1
grep -Fx 'cases=274 failures=0' "$out/board.log"
