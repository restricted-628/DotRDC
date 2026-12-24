#!/bin/sh
# Run from any directory with the selected KOS_BASE and SH toolchain in PATH.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/core-platform-XXXXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Os -std=gnu17 -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -D_arch_dreamcast -D_arch_sub_pristine -D__DREAMCAST__ -Iinclude -Isrc -I"$out" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include"
for unit in kos_disc kos_hsync kos_boot_services; do
    "$cc" "$@" -c "dreamcast/platform/$unit.c" -o "$out/$unit.o"
done
for unit in src/core/main.c src/ai/talogic.c src/render/rhbase.c src/game/szgame.c src/battle/szevent.c src/game/szview_look.c src/system/szpad.c src/rules/ta_misc.c \
            src/game/shface.c src/campaign/tkcamp.c src/campaign/taku_camp.c src/battle/szmodel.c src/system/sztext.c; do
    "$cc" "$@" -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c "$unit" -o "$out/$(basename "$unit" .c).o"
done
nm=${cc%gcc}nm
"$nm" "$out/tkcamp.o" "$out/taku_camp.o" "$out/shface.o" "$out/szmodel.o" "$out/sztext.o" >"$out/capture-symbols"
for sym in dotr_campaign_capture_stone dotr_campaign_capture_opening dotr_campaign_face_capture dotr_text_finish_effect_requests dotr_szmodel_advance_all; do
    grep -q " T _${sym}$" "$out/capture-symbols"
done
if grep -E ' _(SzModel_LoadTex(ture|Anim)_Pipe|ShFace_(Prim|Draw|DrawOne|Draw_Pipe)|TkCamp_Draw(_After|_Pipe)?|Taku_Camp_(2D|STONE|Clouds|EnemyModel_Disp)|SzText_(Load|DoRequest)|RhBase_.*(Vif|Gs).*|ExSortPrim_Pipe)$' "$out/capture-symbols"; then exit 1; fi
"$nm" "$out/sztext.o" >"$out/registry-symbols"
if grep -q ' _RhText_BindAddress$' "$out/registry-symbols"; then exit 1; fi
"$nm" "$out/szgame.o" "$out/szevent.o" >"$out/screen-symbols"
for sym in dotr_game_boot_dialogs dotr_game_title_snapshot dotr_game_cold_loading dotr_game_loading_advance SzEvent_Init SzEvent_Term; do
    grep -q " T _${sym}$" "$out/screen-symbols"
done
if grep -E ' _(SzGame_ModeDraw|SzGame_DrawMenu|lSzGame_(DrawTitle|TEXTURE_TEST)|SzEvent_Draw|RhBase_.*(Vif|Gs)|ExSortPrim)' "$out/screen-symbols"; then exit 1; fi
for unit in szsound sd_queue; do
    "$cc" "$@" -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_SFX_BANKS \
        -c "src/sound/$unit.c" -o "$out/$unit.o"
done
"$cc" "$@" -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_SFX_BANKS \
    -c dreamcast/tests/native_bank_queue.c -o "$out/native_bank_queue.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--defsym,_soundOutRelated=_soundState+8 \
    "$out/native_bank_queue.o" "$out/szsound.o" "$out/sd_queue.o" -lc -lgcc -o "$out/banks.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/banks.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *bank_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/banks.log" 2>&1
grep -E '^checks=[1-9][0-9]* failures=0$' "$out/banks.log"
if "$nm" -u "$out/ta_misc.o" | grep -E ' _(SzDuel_(StartCardSession|SetupCard|DrawCard|FinishCardSession)|ExGetMyOT)$'; then exit 1; fi
"${cc%gcc}ld" -EL -r --gc-sections -u _dotr_native_game_open -u _dotr_native_game_flip -u _SzGame_PlayMovie \
    "$out/rhbase.o" "$out/szgame.o" -o "$out/native-screen.rel"
if "${cc%gcc}objdump" -r "$out/native-screen.rel" | grep -E ' _(sceGs|sceVif|sceDma|RhBase_.*RenderFrame|dotr_submit_clear_packet)'; then exit 1; fi
if "$nm" --defined-only "$out/rhbase.o" "$out/szgame.o" | grep -E ' _(RhBase_Init|RhBase_FlipBuffer|lRhBase_InitScreenVariables|lRhBase_InitGsAndVif|lRhBase_SetRandomDither|SzGame_ClearGsMem|sceGs[^ ]*|dotr_display_open|dotr_display_flip|dotr_submit_clear_packet)$'; then exit 1; fi
if "$nm" -u "$out/szpad.o" | grep -Ei 'scePad|padStates|controllerTwoBuffer|D_00325C'; then exit 1; fi
"$nm" -u "$out/talogic.o" | grep -q '_dotr_game_elapsed_us$'
if "$nm" -u "$out/talogic.o" | grep -q '_SzGame_GetHSyncCount$'; then exit 1; fi
if "$nm" -u "$out/main.o" | grep -Eq '(_func_0019B0F8|_D_002B8F[0-9A-F]{2}|_RhBase_Init|_SzGame_ClearGsMem|_dotr_set_scanout|_RhBase_GetBufferFormatEx)$'; then exit 1; fi
if "$nm" -u "$out/szgame.o" | grep -q '_RhText_BindAddress$'; then exit 1; fi
"$cc" "$@" -c dreamcast/graphics/duel_large_card_upload.c -o "$out/duel_large_card_upload.o"
"$cc" "$@" -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -c dreamcast/graphics/practice_card_frame.c -o "$out/practice_card_frame.o"
"$cc" "$@" -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c src/duel/szduel_cards.c -o "$out/szduel_cards.o"
"$cc" "$@" -c dreamcast/graphics/practice_afterimage.c -o "$out/practice_afterimage.o"
# Keep the non-optimized game path honest too. A run-time null capture
# branch used to pull the entire offscreen renderer back into this link.
for unit in szduel_act szduel_window szduel_main; do
    "$cc" "$@" -O0 -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c "src/duel/$unit.c" -o "$out/$unit.o"
done
"$cc" "$@" -O0 -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c src/campaign/taku_camp_act.c -o "$out/taku_camp_act.o"
# Check both ends of the old menu/session chain at object level. Retiring
# only the leaf writer would leave unresolved callers hidden by link GC.
for unit in src/battle/szbattle.c src/render/rhmodel.c src/game/szmsg.c \
            src/campaign/taku_ui.c src/campaign/taku_camp_cinema.c \
            src/duel/szduel_builddeck.c src/duel/szduel_customduel.c src/duel/szduel_trade.c; do
    "$cc" "$@" -O0 -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c "$unit" -o "$out/$(basename "$unit" .c).o"
done
"$nm" -g "$out"/szduel_*.o "$out"/taku_*.o "$out/tkcamp.o" "$out/szmsg.o" \
    "$out/sztext.o" "$out/szbattle.o" "$out/rhmodel.o" >"$out/menu-symbols"
for sym in dotr_battle_capture_stage dotr_campaign_capture_map dotr_campaign_dialogue_capture dotr_campaign_window_emit \
    dotr_campaign_cinema_capture dotr_viewer_visit_scene dotr_duel_capture_units \
    dotr_native_deck_detail_pictures dotr_trade_prompts_capture dotr_duel_window_icon_capture \
    dotr_trade_capture dotr_editor_capture dotr_custom_capture \
    SzDuel_ActMapEdit SzDuel_ActCustomDuel SzDuel_ActTrade SzMsg_Initialize SzText_FreeRequest; do
    grep -q " T _${sym}$" "$out/menu-symbols"
done
if grep -E ' _(RhBase_.*(VifPacketArea|UserGsAddress|ZBufferMode)|RhText_SetTextureFlush|ExGetMyOT|ExSortPrim(_Pipe)?|SzMsg_.*_Pipe|SzModel_(Draw.*|ExSort)_Pipe|SzText_(.*_Pipe|GetClutGsAddr)|l?SzDuel_(Draw.*|StartWindowSession.*)_Pipe|SzBattle_DrawStage_Pipe|RhModel_Draw|Taku_Prim_Set_.*)$' "$out/menu-symbols"; then exit 1; fi
# Look before section GC too: a dead fallback must not keep GS uploads or
# the scratchpad cursor chain in the game objects.
"$nm" "$out/szduel_cards.o" "$out/szduel_main.o" >"$out/card-stage-symbols"
if grep -E ' _(ExGetMyOT|ExSort.*_Pipe|RhBase_.*VifPacketArea|dotr_effect_scratchpad|SzText_.*_Pipe)$' "$out/card-stage-symbols"; then exit 1; fi
"$nm" "$out/szduel_window.o" "$out/taku_camp.o" "$out/taku_camp_act.o" >>"$out/card-stage-symbols"
for sym in dotr_duel_capture_card_draw dotr_duel_capture_leader_base dotr_duel_capture_stage_models \
    dotr_duel_capture_stage_walls dotr_duel_capture_field_marks dotr_duel_capture_player_panels \
    dotr_duel_capture_hand_draw dotr_game_card_popups dotr_campaign_starter_capture; do
    grep -q " T _${sym}$" "$out/card-stage-symbols"
done
if grep -E ' _(l?SzDuel_(StartCardSession.*|FinishCardSession.*|SetupCard2?|Draw(Card|JoinCard|JoinFade|Dialog|Window|Stage.*|LeaderBase|BoxCursor|Cursor|Line))_Pipe|lSzDuel_SetupCardTexture|Taku_Camp_Card_Get|Taku_DECK_CARD_DISP)$' "$out/card-stage-symbols"; then exit 1; fi
"${cc%gcc}ld" -EL -r --gc-sections -u _dotr_practice_cards_capture -u _TaLib_c615 \
    -u _SzDuel_StartCardSession -u _SzDuel_SetupCard -u _SzDuel_DrawCard -u _SzDuel_FinishCardSession \
    "$out/ta_misc.o" "$out/szduel_act.o" "$out/szduel_window.o" "$out/szduel_cards.o" \
    "$out/practice_afterimage.o" "$out/practice_card_frame.o" -o "$out/native-cards.rel"
"${cc%gcc}objdump" -r "$out/native-cards.rel" >"$out/native-cards.refs"
if grep -E ' _(sceGs|sceVif|RhBase_.*(RenderFrame|VifPacketArea|ZBufferMode)|SzDuel_.*Card.*_Pipe)' "$out/native-cards.refs"; then exit 1; fi
if grep -E ' _(ExAssignAlpha|ExAssignClamp|Ex3d_NodeV2S|dotr_effect_scratchpad|SzDuel_SetCardDefPrioZ|SzDuel_GetCardNode(OnScreen)?|RhGeom_(Push|Pop)Matrix)$' "$out/native-cards.refs"; then exit 1; fi
"$cc" "$@" -c dreamcast/tests/overlay_sim_assert.c -o "$out/overlay_sim_assert.o"
for probe in vmu_probe card_session rule_cards hand_priority core_platform native_field_wait core_texture_requests native_texture_requests core_disc_wait disc_dma_route core_asset_reads prepared_texture_dma disc_wave_route maple_game_input; do
    "$cc" "$@" -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c "dreamcast/tests/$probe.c" -o "$out/$probe.o"
    if test "$probe" = core_platform; then extra="$out/kos_disc.o $out/kos_hsync.o"; end=core_result
    elif test "$probe" = vmu_probe; then extra="$out/kos_boot_services.o"; end=probe_result
    elif test "$probe" = card_session; then extra="$out/szduel_cards.o $out/practice_afterimage.o"; end=session_result
    elif test "$probe" = rule_cards; then extra="$out/ta_misc.o $out/practice_card_frame.o $out/overlay_sim_assert.o"; end=rules_result
    elif test "$probe" = hand_priority; then extra="$out/szduel_window.o"; end=hand_result
    elif test "$probe" = native_field_wait; then extra="$out/rhbase.o"; end=field_result
    elif test "$probe" = core_disc_wait; then extra=""; end=wait_result
    elif test "$probe" = core_asset_reads; then extra="$out/szview_look.o"; end=asset_result
    elif test "$probe" = prepared_texture_dma; then extra="$out/duel_large_card_upload.o"; end=dma_result
    elif test "$probe" = disc_wave_route; then extra="$out/kos_disc.o"; end=wave_result
    elif test "$probe" = maple_game_input; then extra="$out/szpad.o"; end=pad_result
    elif test "$probe" = disc_dma_route; then extra="$out/kos_disc.o"; end=route_result
    else extra=""; end=texture_result; fi
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        "$out/$probe.o" $extra -lc -lgcc -o "$out/$probe.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$probe.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex "break *$end" -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/$probe.log" 2>&1
    grep -E '^checks=[1-9][0-9]* failures=0$' "$out/$probe.log"
done
