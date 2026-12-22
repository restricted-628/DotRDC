#!/bin/sh
# Supply the selected release compile directory, not a disc or a map-only build.
set -eu
cd "$(dirname "$0")/../.."
b=${1:?directory containing the campaign, Practice and scene-bank game objects}
cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/departure-XXXXXXXX)
echo "$out"
"$cc" -ml -m4-single -Os -std=gnu17 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -DDOTR_DREAMCAST_CAMPAIGN_MAP -Iinclude -Isrc -c dreamcast/tests/campaign_departure.c -o "$out/test.o"
# Other events share the same switch, including movie, card and ending
# code. Trap if any of those calls or the legacy model loader is reached.
set --
for symbol in dotr_native_unsupported SzModel_LoadMerge dotr_campaign_map_select SzText_LoadMerge \
    SzEffect_Entry dotr_sound_cloud_pair SzSound_PlaySE SzData_SetMapEditFlag \
    SzPad_Check dotr_file_movie_enter dotr_sound_movie_enter dotr_movie_play_id \
    dotr_sound_movie_leave dotr_file_movie_leave SzFade_Entry SzSound_StopBGM \
    TkMc_Load_Main TkMc_Custom_Main TkMc_Trade_Load_Main TkMc_Trade_Save_Main \
    TkMc_Check_Main dotr_vmu_picker_slot_key dotr_vmu_save_menu_frame SzDuel_CloseMsgPopup \
    SzDuel_OpenMsgPopup dotr_vmu_load_menu_frame TkMc_Save_Main __newlib_lock_release_recursive \
    __newlib_lock_acquire_recursive __newlib_lock_init_recursive _free_r _malloc_r \
    __newlib_lock_close_recursive _realloc_r _read_r _write_r \
    _lseek_r _close_r __assert_func _calloc_r \
    _fstat_r _isatty_r; do
    set -- "$@" "-Wl,--defsym=_$symbol=_unexpected"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/test.o" "$b/src/campaign/tkcamp.o" "$b/src/campaign/taku_camp.o" \
    "$b/src/campaign/taku_camp_cinema.o" "$b/src/game/szgame.o" \
    "$b/resident_data.o" "$b/screen_data.o" "$b/src/campaign/taku_ui.o" \
    -Wl,--wrap=Taku_Coord_Set,--wrap=Taku_3D_2D_Set "$b/src/sdk/dreamcast/numeric.o" \
    "$@" -lm -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *result' -ex 'break *unexpected' -ex run \
    -ex 'set $r15=0x3f0000' -ex continue -ex 'info registers pc pr' \
    -ex 'printf "checks=%u failures=%u first=%u route=%u\n", *(unsigned*)&checks, *(unsigned*)&failures, *(unsigned*)&first, *(unsigned*)&route' \
    -ex 'x/160uw &slots' >"$out/check.log" 2>&1
grep -q 'in result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0 route=3$' "$out/check.log"
