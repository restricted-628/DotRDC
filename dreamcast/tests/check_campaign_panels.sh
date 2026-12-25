#!/bin/sh
# KOS_BASE=... sh dreamcast/tests/check_campaign_panels.sh <opening bundle> [sh-elf-gcc]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
bundle=$1
cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/campaign-panels-XXXXXXXX)
echo "$out"
set -- -ml -m4-single -ffreestanding -fno-strict-aliasing -std=gnu17 -fdata-sections -ffunction-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_OPENING \
    -DDOTR_DREAMCAST_CAMPAIGN_STARTER -Isrc -Iinclude
"$cc" "$@" -O0 -c src/campaign/taku_camp.c -o "$out/game.o"
"$cc" "$@" -O0 -c src/campaign/taku_ui.c -o "$out/ui.o"
set -- "$@" -Os -Wall -Wextra -Werror -D_arch_dreamcast -Idreamcast/graphics -Idreamcast/math \
    -Idreamcast/storage -I"$bundle/headers" -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks -I"$ovl"
"$cc" "$@" -Wa,-I"$bundle/files" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/campaign_panels.c dreamcast/graphics/campaign_narration.c \
    "dreamcast/tests/asset_checks/sha256.c" "$out/game.o" "$out/ui.o" -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *panel_result' -ex run -ex 'set $r15=0x700000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' >"$out/check.log" 2>&1
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
