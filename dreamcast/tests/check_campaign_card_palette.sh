#!/bin/sh
# Usage: KOS_BASE=... sh dreamcast/tests/check_campaign_card_palette.sh <compile-dir> [sh-elf-gcc] [trace]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
headers=$1
cc=$(command -v "${2:-sh-elf-gcc}")
test -f "$headers/campaign_stone_textures.inc"
out=$(mktemp -d build/dreamcast/campaign-card-palette-XXXXXX)
echo "$out"
case "${3:-}" in
    trace) set -- -DDOTR_DC_PVR_TRACE -DNDEBUG ;;
    "") set -- ;;
    *) exit 2 ;;
esac
"$cc" "$@" -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -Wall -Wextra -Werror -D_arch_dreamcast -DDOTR_DREAMCAST -DDOTR_DC_VMU_FILE_PICKER \
    -Iinclude -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -I"$headers" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$ovl" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    dreamcast/tests/campaign_card_palette.c dreamcast/graphics/card_text.c \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *palette_result' -ex run -ex 'set $r15=0x700000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in palette_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
