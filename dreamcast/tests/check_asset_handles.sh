#!/bin/sh
# Simulate the real file-owner and VRAM code against a controlled disc driver.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the game SDK}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/asset-handles-XXXXXXXX)
sh-elf-gcc -ml -m4-single -Os -std=gnu17 -D_arch_dreamcast -D_arch_sub_pristine \
    -D__DREAMCAST__ -DDOTR_DATA_AFS -ffunction-sections -fdata-sections \
    -Iinclude -Idreamcast/storage -I"$KOS_BASE/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -nostdlib \
    -Wl,-e,_main,-Ttext,0x1000,--gc-sections dreamcast/tests/asset_handles.c \
    dreamcast/platform/kos_disc.c dreamcast/storage/vram_read.c -lc -lgcc -o "$out/handles.elf"
sh-elf-gdb -nx -q -batch "$out/handles.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *handle_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/run.log" 2>&1
grep -Fx 'checks=504 failures=0' "$out/run.log"
