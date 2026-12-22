#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
tables=${1:?directory containing practice_palette.inc}
cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/map-world-XXXXXXXX)
echo "$out"
python3 -B dreamcast/graphics/tools/cook_maple_textures.py "$out"
"$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -ffp-contract=off -D_arch_dreamcast -DDOTR_DREAMCAST -DNDEBUG -I"$out" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -c dreamcast/graphics/card_frame.c -o "$out/card_frame.o"
"$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -ffp-contract=off -D_arch_dreamcast -DDOTR_DREAMCAST \
    -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_MAP -DNDEBUG -Wall -Wextra -Werror \
    -Iinclude -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -I"$tables" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -I"$ovl" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    dreamcast/graphics/practice_actor_game.c dreamcast/graphics/campaign_map_world.c \
    dreamcast/graphics/campaign_map_fade.c "$out/card_frame.o" -Wa,-I"$out" \
    dreamcast/tests/campaign_map_world.c -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *map_world_result' -ex run -ex 'set $r15=0x300000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in map_world_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
