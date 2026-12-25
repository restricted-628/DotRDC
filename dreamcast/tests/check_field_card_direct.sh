#!/bin/sh
# Pass the generated practice headers directory and the matching DUELFLD.PVR.
set -eu
: "${KOS_BASE:?select KOS Experimental}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
cc=$(command -v "${3:-sh-elf-gcc}")
headers=$(cd "$1" && pwd)
pack=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
cd "$(dirname "$0")/../.."
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/field-card-XXXXXXXX)
if [ ! -f "$headers/field_faces.inc" ]; then
    python3 -B -c 'from pathlib import Path; import sys
from dreamcast.graphics.tools.cook_field_faces import cook
from dreamcast.graphics.tools.cook_hand_bases import cook_crops
cook_crops(Path(sys.argv[1]).parent/"files/UI", Path(sys.argv[2]))
cook(Path(sys.argv[1]).parent, Path(sys.argv[2]))' "$headers" "$out"
fi
overlay="$ovl"
set -- -ml -m4-single -Os -std=gnu17 -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -D_arch_dreamcast -D_arch_sub_pristine -D__DREAMCAST__ \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -Idreamcast/graphics \
    -Idreamcast/storage -Idreamcast/math -I"$out" -I"$headers" -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks -I"$overlay" -I"$KOS_BASE/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include"
"$cc" "$@" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/field_card_direct.c dreamcast/graphics/duel_field_card_media.c \
    dreamcast/graphics/duel_card_cache.c dreamcast/graphics/duel_card_canvas.c \
    dreamcast/graphics/duel_large_card_io.c \
    dreamcast/graphics/duel_large_card_canvas.c "dreamcast/tests/asset_checks/sha256.c" -lc -lgcc -o "$out/test.elf"
bytes=$("${cc%gcc}nm" -S "$out/test.elf" | awk '$4=="_pack"{print "0x" $2}')
test "$(wc -c < "$pack")" -eq "$((bytes))"
cp "$pack" "$out/pack.bin"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *field_card_result' -ex run -ex 'set $r15=0xf0000' \
    -ex "restore $out/pack.bin binary &pack" -ex continue \
    -ex 'printf "checks=%u failures=%u first_line=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first_failure' >"$out/test.log" 2>&1
echo "$out/test.log"
grep -E '^checks=[1-9][0-9]* failures=0 first_line=0$' "$out/test.log"
