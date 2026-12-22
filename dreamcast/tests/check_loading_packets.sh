#!/bin/sh
# Usage: KOS_BASE=... sh dreamcast/tests/check_loading_packets.sh <compile-dir> [sh-elf-gcc]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
headers=$1
cc=$(command -v "${2:-sh-elf-gcc}")
test -f "$headers/loading.generated.h"
out=$(mktemp -d build/dreamcast/loading-packets-XXXXXX)
echo "$out"
"$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -Wall -Wextra -Werror -D_arch_dreamcast -DDOTR_DREAMCAST \
    -Iinclude -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -I"$headers" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$ovl" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    dreamcast/tests/loading_packets.c \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *loading_done' -ex run -ex 'set $r15=0x700000' -ex continue \
    -ex 'printf "checks=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&errors' \
    >"$out/check.log" 2>&1
grep -q 'in loading_done' "$out/check.log"
grep -E '^checks=[1-9][0-9]* errors=0$' "$out/check.log"
