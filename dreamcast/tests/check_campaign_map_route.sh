#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
tables=${1:?directory with cooked map face and event headers and UI files}
cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/map-route-check-XXXXXXXX)
echo "$out"
"$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -ffp-contract=off -D_arch_dreamcast -DDOTR_DREAMCAST \
    -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_MAP -DNDEBUG \
    -Iinclude -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -I"$tables" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks -I"$ovl" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -Wa,-I"$tables/UI" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/campaign_map_route.c dreamcast/graphics/campaign_face_draw.c \
    "dreamcast/tests/asset_checks/sha256.c" -lc -lgcc -o "$out/route.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/route.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *route_result' -ex run -ex 'set $r15=0x300000' \
    -ex continue -ex 'printf "checks=%u failures=%u first=%u\n", *(unsigned*)&checks, *(unsigned*)&failures, *(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in route_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
