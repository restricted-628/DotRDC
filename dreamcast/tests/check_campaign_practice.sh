#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/campaign-practice-XXXXXX); echo "$out"
python3 -B - "$elf" "$out" <<'PY'
from pathlib import Path
import sys,struct
sys.path.insert(0,'dreamcast')
from effect_entries import image_reader
elf,out=map(Path,sys.argv[1:]); read=image_reader(elf.read_bytes())
# The lesson decks are pairs 17/18 .. 25/26 in the retail 41-card table.
decks=['{'+','.join(str(w&4095) for w in struct.unpack('<41H',read(0x2d0970+82*n,82)))+'}'
       for n in range(17,27)]
(out/'practice_decks.h').write_text('static const u16 practice_decks[10][41]={'+','.join(decks)+'};\n')
PY
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -fkeep-static-functions -fdiagnostics-color=never -Werror=return-local-addr -Werror=overflow \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -Iinclude -Isrc
for f in src/campaign/taku_camp_act.c src/game/szgame.c src/game/szfade.c src/system/szdata.c \
    src/system/sztext.c src/sound/szsound.c src/duel/szduel_board.c src/duel/szduel_ui.c \
    src/battle/szeffect.c src/render/rhmem.c src/sdk/dreamcast/game_runtime.c; do
    case $f in src/sdk/*) game="";; *) game=-DDOTR_DREAMCAST_GAME;; esac
    "$cc" "$@" $game -c "$f" -o "$out/$(basename "$f").o"
done
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B dreamcast/screen_data.py "$elf" "$out/screen.S"
for f in "$out"/resident.S "$out"/screen.S; do "$cc" -ml -m4-single -c "$f" -o "$f.o"; done
"$cc" "$@" -DDOTR_DREAMCAST_GAME -I"$out" -c dreamcast/tests/campaign_practice.c -o "$out/guest.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=SzSound_PlayBGM,--wrap=SzMem_Free \
    "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *campaign_practice_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first_bad=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures, *(unsigned int*)&first_bad' >"$out/run.log" 2>&1
grep -Ex 'checks=[1-9][0-9]* failures=0 first_bad=0' "$out/run.log"
