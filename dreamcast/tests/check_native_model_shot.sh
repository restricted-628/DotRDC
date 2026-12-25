#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
cc=$(command -v "${1:-sh-elf-gcc}")
board=
if [ "${2:-}" = board ]; then board=-DDOTR_BOARD_VQ; fi
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/native-shot-XXXXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- $board -ml -m4-single -Os -std=gnu17 -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -ffp-contract=off -D_arch_dreamcast -D_arch_sub_pristine -D__DREAMCAST__ \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out" -Idreamcast/graphics \
    -Idreamcast/math -Idreamcast/storage -I"$KOS_BASE/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -isystem "$KOS_BASE/addons/include"
for file in src/duel/szduel_board.c dreamcast/tests/native_leader_fade.c \
            src/battle/szeffect.c src/battle/szmodel.c dreamcast/graphics/practice_selection_tint.c \
            dreamcast/graphics/battle_flare.c dreamcast/graphics/battle_flare_pvr.c \
            dreamcast/graphics/practice_model_shot.c dreamcast/tests/native_model_shot.c; do
    "$cc" "$@" -c "$file" -o "$out/$(basename "$file" .c).o"
done
if "${cc%gcc}nm" "$out/szmodel.o" | grep -E ' _(SzModel_(Draw.*_Pipe|ShotTexture.*|SetDrawCache)|lSzModel_Draw_DefFunc|RhBase_.*RenderFrame)$'; then exit 1; fi
"$cc" "$@" -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 "$out"/*.o -lc -lgcc -o "$out/test.elf"
if "${cc%gcc}nm" "$out/test.elf" | grep -E ' _(sce(Gs|Vif)|RhBase_|SzModel_(Draw|ShotTexture)|ExSortPrim)'; then exit 1; fi
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *shot_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "failed_line=%u\nchecks=%u failures=%u\n", *(unsigned int*)&failed_line,*(unsigned int*)&checks,*(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -E '^checks=[1-9][0-9]+ failures=0$' "$out/run.log"
