#!/bin/sh
# Usage: KOS_BASE=... sh dreamcast/tests/check_practice_palette.sh <compile-dir> [sh-elf-gcc] [actor-headers] [page-root]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
headers=$1
cc=$(command -v "${2:-sh-elf-gcc}")
test -f "$headers/practice_palette.inc"
out=$(mktemp -d build/dreamcast/palette-test-XXXXXX)
pvr="$KOS_BASE/kernel/arch/dreamcast/hardware/pvr"
recipes=${3:-$headers}
pages=${4:-$headers}
# A packed build also retains its pre-pack plan at the root. Use the same
# starter roster and page layout as the resident unless explicitly overridden.
if [ -z "${3:-}" ] && [ -f "$headers/afs-recipes/practice_actor_plan.inc" ]; then
    recipes=$headers/afs-recipes
fi
set --
if grep -q '^#define DOTR_FIELD_ACTOR_PAGES ' "$recipes/practice_actor_plan.inc"; then
    set -- dreamcast/storage/model_range.c "-Wa,-I$pages"
fi
"$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -D_arch_dreamcast \
    -ffunction-sections -fdata-sections -Iinclude -Idreamcast/storage -Idreamcast/graphics \
    -I"$recipes" -I"$headers" -Idreamcast/math -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks -I"$ovl" \
    -Wa,-I"$headers" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--wrap=pvr_txr_surface_upload_part,--wrap=calloc,--wrap=free \
    "dreamcast/tests/asset_checks/sha256.c" \
    "$@" dreamcast/tests/practice_palette.c dreamcast/graphics/duel_window_assets.c \
    dreamcast/graphics/model_texture_motion.c dreamcast/graphics/retained_field.c \
    dreamcast/graphics/duel_window_icon.c "$pvr/pvr_texture.c" "$pvr/pvr_texture_layout.c" \
    -lc -lgcc -o "$out/test.elf"
# The fixture embeds both full files. Keep the stack above their combined
# extent in the 16 MiB simulator; the game reads individual ranges.
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex 'sim set-memory-size 24' -ex load \
    -ex 'break *main' -ex 'break *palette_result' -ex run -ex 'set $r15=0xff0000' -ex continue \
    -ex 'printf "checks=%u errors=%u line=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first_failure' >"$out/check.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 line=0$' "$out/check.log" || {
    tail -10 "$out/check.log"
    exit 1
}
