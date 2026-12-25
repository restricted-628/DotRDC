#!/bin/sh
# KOS_BASE=... sh dreamcast/tests/check_practice_hud_palette.sh <HUD headers> <base headers> [sh-elf-gcc]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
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
        -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$ovl" \
        -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" "$@"
}
for unit in duel_window_media duel_window_assets practice_hud_frame practice_lesson; do
    build -c "dreamcast/graphics/$unit.c" -o "$out/$unit.o"
done
run() {
    name=$1
    done_symbol=$2
    shift 2
    build "dreamcast/tests/$name.c" dreamcast/tests/overlay_sim_assert.c "$out"/*.o "$@" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        -lc -lgcc -o "$out/$name.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$name.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex "break *$done_symbol" -ex run -ex 'set $r15=0x700000' -ex continue \
        -ex 'printf "checks=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&errors' \
        >"$out/$name.log" 2>&1
    grep -q "in $done_symbol" "$out/$name.log"
    echo "$name"
    grep -E '^checks=[1-9][0-9]* errors=0$' "$out/$name.log"
}
run screen_fade fade_done
run practice_preview preview_done
run title_crystals crystal_done -DDOTR_CRYSTAL_SIZE=32
run title_crystals crystal_done -DDOTR_CRYSTAL_SIZE=64
run practice_layers layers_done
run stage_cache stage_cache_done
build -c src/sdk/dreamcast/vu0_vectors.c -o "$out/board-transform.o"
run board_quad board_quad_done "$KOS_BASE/addons/lib/dreamcast/libPVR.a"
run practice_hud_palette hud_palette_done
run c611_palette c611_palette_result
run seal_palette seal_palette_done
build -c dreamcast/graphics/practice_stage_frame.c -o "$out/stage_frame.o"
run stage_packet_budget stage_done
if test -f "$headers/afs-recipes/campaign_stone_shades.inc"; then
    run opening_packet_cache cache_done -DDOTR_DATA_AFS -I"$headers/afs-recipes"
else
    run opening_packet_cache cache_done
fi
run opening_strip strip_done dreamcast/math/model_vertex.c -O2 -DNDEBUG -ffp-contract=off -Wa,--isa=sh4
run replay_copy replay_done
build -c dreamcast/graphics/duel_card_cache.c -o "$out/card_cache.o"
driver=$KOS_BASE/kernel/arch/dreamcast/hardware/pvr
graphics=$driver
if test -d "$KOS_BASE/addons/libPVR/src"; then graphics=$KOS_BASE/addons/libPVR/src; fi
for unit in pvr_mem_reservation pvr_texture_layout pvr_texture_reservation; do
    build -c "$driver/$unit.c" -o "$out/$unit.o"
done
build -c "$graphics/pvr_texture_residency.c" -o "$out/pvr_texture_residency.o"
run practice_residency residency_done
