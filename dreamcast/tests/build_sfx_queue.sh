#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
banks=${1:?cooked SFB directory}; elf=${2:?original US ELF}; mkdc=${3:?mkdcdisc}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/sfx-queue-XXXXXX)
echo "$out"
mkdir -p "$out/files/SFX"
for b in SYSTEM0 CARD00 M013 M035; do cp "$banks/$b.SFB" "$out/files/SFX/"; done
python3 -B - "$out" "$elf" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0,'dreamcast')
from screen_data import emit
from disc_map import emit as disc
from effect_entries import read_tables
out,elf=map(Path,sys.argv[1:])
emit(elf,out/'screen.S'); disc(elf,out/'disc.c')
table=read_tables(elf.read_bytes())[1]
(out/'cards.c').write_text('unsigned short AlternateCardIds[]={'+','.join(map(str,table))+'};')
PY
flags=; extra=; game=; guest=dreamcast/tests/sfx_queue.c
if [ "${4:-}" = voices ]; then
    flags=-DDOTR_DC_SFX_VOICES
    game="src/sound/sd.c src/sound/sd_stream.c"
    extra="src/sdk/dreamcast/sfx_voice.c src/sdk/dreamcast/sound_work.c dreamcast/platform/kos_voice.c"
    guest=dreamcast/tests/sfx_voices.c
fi
set --
if [ -n "${DOTR_BGM_SND_IFACE:-}" ]; then
    set -- "$DOTR_BGM_SND_IFACE"
fi
for src in src/sound/szsound.c src/sound/sd_queue.c src/sound/sdrpc.c src/duel/szduel_state.c src/sdk/dreamcast/file_strings.c $game; do
    kos-cc -std=gnu17 -ffreestanding -fno-strict-aliasing -O0 -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_SFX_BANKS $flags -Iinclude -Isrc -c "$src" -o "$out/$(basename "$src").o"
done
kos-cc -std=gnu17 -O2 -Iinclude "$out"/*.o "$out/cards.c" "$out/screen.S" "$out/disc.c" \
    src/sdk/dreamcast/sfx_bank.c src/sdk/dreamcast/sfx_read.c dreamcast/platform/kos_disc.c \
    dreamcast/platform/kos_sfx.c $extra "$guest" "$@" -Wl,--gc-sections -o "$out/guest.elf"
"$mkdc" -N -n "DotRDC SFX queue" -D "$out/files" -e "$out/guest.elf" -o "$out/guest.cdi"
