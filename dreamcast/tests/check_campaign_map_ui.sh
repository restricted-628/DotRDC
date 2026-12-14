#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?retail NTSC-U executable}
cc=$(command -v "${2:-sh-elf-gcc}")
: "${KOS_BASE:?select the KOS SDK}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/map-panel-XXXXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/resident.o"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_MAP \
    -DDOTR_DREAMCAST_BATTLE_WORLD -Iinclude -Isrc -ffunction-sections -fdata-sections
for name in tkcamp taku_ui taku_camp_cinema taku_camp_act; do
    "$cc" "$@" -c "src/campaign/$name.c" -o "$out/$name.o"
done
"$cc" "$@" -c dreamcast/tests/campaign_map_ui.c -o "$out/game.o"
"$cc" "$@" -Os -ffp-contract=off -D_arch_dreamcast -DNDEBUG \
    -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -I"$KOS_BASE/include" \
    -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -I"$KOS_BASE/addons/libkosoverlay" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/graphics/campaign_window_draw.c dreamcast/tests/campaign_map_packets.c \
    "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *map_ui_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u error=%d\n", *(unsigned*)&checks, *(unsigned*)&failures, *(unsigned*)&first, *(int*)&error' >"$out/check.log" 2>&1
grep -q 'in map_ui_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0 error=0$' "$out/check.log"
