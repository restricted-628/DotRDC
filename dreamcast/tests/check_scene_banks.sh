#!/bin/sh
# KOS_BASE=... sh dreamcast/tests/check_scene_banks.sh <opening bundle> <bank build> <title files> [effect files]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS SDK}"
bundle=$1
build=$2
out=$(mktemp -d build/dreamcast/scene-banks-XXXXXXXX)
echo "$out"
title=$3
if [ -n "${4:-}" ]; then
    set -- -DDOTR_DUEL_BANKS -Wa,-I"$4"
else
    set --
fi
sh-elf-gcc -ml -m4-single -ffreestanding -fno-strict-aliasing -std=gnu17 -fdata-sections -ffunction-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_OPENING -DDOTR_SCENE_BANKS \
    -Os -Wall -Wextra -Werror -D_arch_dreamcast -Iinclude -Idreamcast/graphics -Idreamcast/math \
    -Idreamcast/storage -I"$build" -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/libOVL" \
    "$@" -Wa,-I"$build" -Wa,-I"$bundle/files" -Wa,-I"$title" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/scene_banks.c dreamcast/graphics/scene_bank.c \
    "$KOS_BASE/addons/lib/dreamcast/libOVL.a" -lc -lgcc -o "$out/test.elf"
sh-elf-gdb -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *bank_result' -ex run -ex 'set $r15=0x700000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u RAM=%u reads=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first,*(unsigned*)&peak,*(unsigned*)&total' >"$out/check.log" 2>&1
grep -E '^checks=[1-9][0-9]* failures=0 first=0 RAM=[1-9][0-9]* reads=(28|37)$' "$out/check.log"
