#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
elf=${2:?supply your original NTSC-U executable}
modules=${3:-}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/native-entries-XXXXXX)
python3 -B dreamcast/effect_entries.py "$elf" "$out/entries" c000 c572 b737
python3 -B dreamcast/effect_catalog.py "$out/entries/inventory.json" "$out/catalog.c"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for src in "$out"/entries/*.c; do
    "$cc" "$@" -Os -ffp-contract=off -DDOTR_DREAMCAST_MODULE -I"$out" -c "$src" -o "$out/$(basename "$src" .c).o"
done
# Only the transit routine is needed from the vector library. Its unrelated
# matrix callers are independently retargeted in the larger working tree.
sed -n '/^\/\* Moves `pos` a 1\//,/^\/\* Whether bit `bit`/{ /^\/\* Whether bit `bit`/!p; }' \
    src/effect_lib/lk.c >"$out/transit.inc"
"$cc" "$@" -include common.h -x c -c "$out/transit.inc" -o "$out/transit.o"
for src in "$out/catalog.c" src/battle/szeffect.c src/duel/szduel_ui.c \
           src/sdk/dreamcast/game_runtime.c dreamcast/tests/effect_entry_camera.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
if [ -n "$modules" ]; then
    python3 -B dreamcast/tests/effect_header_fixture.py "$modules" "$out/headers.c" c000 c572 b737
    "$cc" "$@" -c "$out/headers.c" -o "$out/headers.o"
    "$cc" "$@" -DDOTR_TEST_MANAGER -c dreamcast/tests/effect_entry_camera.c -o "$out/effect_entry_camera.o"
    "$cc" "$@" -c dreamcast/tests/effect_manager_io.c -o "$out/io.o"
    sed -n '/^s32 SzDuel_Xax2New(/,/^}/p' src/duel/szduel_state.c >"$out/card.inc"
    "$cc" "$@" -include common.h -x c -c "$out/card.inc" -o "$out/card.o"
fi
"$cc" -ml -m4-single -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_entry_result' -ex run -ex 'set $r15=0x3f0000' \
    -ex continue -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -E '^checks=[1-9][0-9]* failures=0$' "$out/run.log"
