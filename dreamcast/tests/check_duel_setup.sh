#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/duel-setup-XXXXXX); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
python3 -B - "$elf" "$out/ids.S" <<'PY'
import sys
from pathlib import Path
sys.path.insert(0,"dreamcast")
from effect_entries import image_reader
ids = image_reader(Path(sys.argv[1]).read_bytes())(0x2cd8a0,1708)
Path(sys.argv[2]).write_text(".data\n.balign 2\n.global _AlternateCardIds\n_AlternateCardIds:\n.byte " +
                             ",".join(map(str,ids))+"\n")
PY
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -I"$out" -Iinclude -Isrc
for f in "$out/resident.S" "$out/ids.S" src/duel/szduel_trade.c src/duel/szduel_customduel.c \
    src/duel/szduel_main.c src/duel/szduel_board.c src/duel/szduel_unit.c \
    src/duel/szduel_act.c src/duel/szduel_state.c src/duel/szduel_map.c src/duel/szduel_cards.c \
    src/system/szdata.c src/render/rhmem.c dreamcast/tests/duel_setup.c; do
    "$cc" "$@" -DDOTR_DREAMCAST_BATTLE_WORLD -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -Wl,--wrap=dotr_duel_card_world,--wrap=dotr_duel_capture_card_draw "$out"/*.o -lc -lgcc -lnosys -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *setup_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "cases=%u failures=%u first_bad=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures, *(unsigned int*)&first_bad' >"$out/run.log" 2>&1
grep '^cases=' "$out/run.log"
grep -Fxq 'cases=12273 failures=0 first_bad=0' "$out/run.log"
