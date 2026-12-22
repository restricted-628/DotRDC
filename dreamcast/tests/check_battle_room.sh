#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/battle-room-XXXXXXXX)
echo "$out"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing -ffunction-sections \
    -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
for name in board map act; do
    "$cc" "$@" -c "src/duel/szduel_$name.c" -o "$out/$name.o"
done
"$cc" "$@" -DDOTR_TEST_BATTLE_ROOM -Dmain=run_duel -c dreamcast/tests/battle_transition.c -o "$out/turn.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _run_duel "$out/turn.o" "$out/act.o" \
    "$out/map.o" "$out/board.o" -o "$out/duel.rel"
# Trap unused game paths as in check_model_startup, never the room under test.
"${cc%gcc}nm" -u "$out/duel.rel" | awk '$2 !~ /^__|^_room_(enter|leave)_tick$|^_mem(set|cpy)$/ {print "--defsym=" $2 "=_dotr_native_unsupported"}' >"$out/unvisited"
"$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -Wall -Wextra -Werror -D_arch_dreamcast -DDOTR_DREAMCAST \
    -Iinclude -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$ovl" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    dreamcast/tests/battle_room.c dreamcast/graphics/battle_room.c "$out/duel.rel" -Wl,@"$out/unvisited" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *room_result' -ex 'break *dotr_native_unsupported' -ex run -ex 'set $r15=0x300000' -ex continue \
    -ex 'printf "checks=%u duel=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&cases,*(unsigned*)&failures,*(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in room_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* duel=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
