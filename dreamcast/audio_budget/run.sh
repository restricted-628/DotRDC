#!/bin/sh
# Test a scoped SH-4 link, with game and device boundary sources kept separate.
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
out=$(mktemp -d "${TMPDIR:-/tmp}/dotr-audio-budget.XXXXXX")
echo "evidence: $out"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -g -ffreestanding \
    -ffunction-sections -fdata-sections -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_ADX_BGM \
    -DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES -Iinclude -Isrc
for unit in src/sound/szsound.c src/sound/sd.c src/sound/sdrpc.c \
    src/sound/sd_queue.c src/sound/sd_stream.c src/render/rhmem.c \
    src/game/szgame.c src/sdk/dreamcast/sound_work.c dreamcast/audio_budget/transition.c
do
    object="$out/$(basename "$unit" .c).o"
    "$cc" "$@" -c "$unit" -o "$object"
done
# The three retail symbols name the same enabled-byte in the game link.
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--defsym,_soundState_2=_soundState,--defsym,_soundOutRelated=_soundState+8 \
    -Wl,--defsym,_D_0034F6E8_2=_soundState+8 "$out"/*.o -lm -lc -lgcc -o "$out/transition.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/transition.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *budget_result' \
    -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "checks=%u failures=%u work_high_water=%u changed_tail=%u movies=%u overlap=%u,%u,%u\n", checks, failures, high_water, changed_tail, movie_calls, movie_overlap[0], movie_overlap[1], movie_overlap[2]' \
    >"$out/run.log" 2>&1
cat "$out/run.log"
grep -Eq '^checks=[1-9][0-9]* failures=0 work_high_water=10880 changed_tail=0 movies=3 overlap=0,7,6$' "$out/run.log"
