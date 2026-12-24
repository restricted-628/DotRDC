#!/bin/sh
# Exercise the real pending walk and effect/duel callers with no disc device.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/board-reveal-XXXXXXXX)
echo "$out"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -O0 -std=gnu17 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -DDOTR_DREAMCAST_PRACTICE_ACTORS -Iinclude -Isrc -I"$out" -I"$KOS_BASE/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include"
for f in src/core/main.c src/battle/szmodel.c src/battle/szeffect.c src/duel/szduel_unit.c src/duel/szduel_board.c; do
    "$cc" "$@" -Dmain=dotr_game_main -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" "$@" dreamcast/tests/board_reveal.c "$out"/*.o -nostdlib \
    -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--defsym,_dotr_practice_mode_active=_test_active \
    -Wl,--defsym,_lSzModel_FreeModel=_test_free,--defsym,_SzModel_Load=_test_load \
    -lc -lgcc -lnosys -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *reveal_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in reveal_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
