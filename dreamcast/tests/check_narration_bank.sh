#!/bin/sh
# KOS_BASE=... sh dreamcast/tests/check_narration_bank.sh <opening bundle> <bank build>
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS SDK}"
bundle=$1
build=$2
out=$(mktemp -d build/dreamcast/narration-bank-XXXXXXXX)
echo "$out"
sh-elf-gcc -ml -m4-single -ffreestanding -fno-strict-aliasing -std=gnu17 -fdata-sections -ffunction-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_OPENING -DDOTR_NARRATION_BANK \
    -Os -Wall -Wextra -Werror -D_arch_dreamcast -Iinclude -Idreamcast/graphics -Idreamcast/math \
    -Idreamcast/storage -I"$build" -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/libOVL" \
    -Wa,-I"$bundle/files" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/narration_bank.c dreamcast/graphics/campaign_narration.c \
    "$KOS_BASE/addons/lib/dreamcast/libOVL.a" -lc -lgcc -o "$out/test.elf"
sh-elf-gdb -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *bank_result' -ex run -ex 'set $r15=0x700000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u RAM=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first,*(unsigned*)&bank_bytes' >"$out/check.log" 2>&1
grep -E '^checks=[1-9][0-9]* failures=0 first=0 RAM=[1-9][0-9]*$' "$out/check.log"
