#!/bin/sh
# KOS_BASE=... sh dreamcast/tests/check_practice_hud_palette.sh <HUD headers> <base headers> [sh-elf-gcc]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
headers=$1
base=$2
cc=$(command -v "${3:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/practice-hud-palette-XXXXXX)
echo "$out"
build() {
    "$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
        -Wall -Wextra -Werror -D_arch_dreamcast -DDOTR_DREAMCAST -DDOTR_DREAMCAST_FIRST_PRACTICE \
        -DDOTR_DREAMCAST_PRACTICE_HOMING -DDOTR_DREAMCAST_PRACTICE_SEALS \
        -Iinclude -Isrc -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -I"$headers" -I"$base" \
        -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
        -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/libkosoverlay" \
        -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" "$@"
}
for unit in duel_window_media duel_window_assets practice_hud_frame practice_lesson; do
    build -c "dreamcast/graphics/$unit.c" -o "$out/$unit.o"
done
run() {
    build "dreamcast/tests/$1.c" dreamcast/tests/overlay_sim_assert.c "$out"/*.o -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        -lc -lgcc -o "$out/$1.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$1.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex "break *$2" -ex run -ex 'set $r15=0x700000' -ex continue \
        -ex 'printf "checks=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&errors' \
        >"$out/$1.log" 2>&1
    grep -q "in $2" "$out/$1.log"
    echo "$1"
    grep -E '^checks=[1-9][0-9]* errors=0$' "$out/$1.log"
}
run screen_fade fade_done
run practice_preview preview_done
run practice_layers layers_done
run stage_cache stage_cache_done
run practice_hud_palette hud_palette_done
run c611_palette c611_palette_result
run seal_palette seal_palette_done
build -c dreamcast/graphics/practice_stage_frame.c -o "$out/stage_frame.o"
run stage_packet_budget stage_done
run opening_packet_cache cache_done
run replay_copy replay_done
build -c dreamcast/graphics/duel_card_cache.c -o "$out/card_cache.o"
for unit in pvr_mem_reservation pvr_texture_layout pvr_texture_reservation pvr_texture_residency; do
    build -c "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/$unit.c" -o "$out/$unit.o"
done
run practice_residency residency_done
