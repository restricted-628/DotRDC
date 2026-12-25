#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?retail NTSC-U executable}
cc=$(command -v "${2:-sh-elf-gcc}")
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/map-panel-XXXXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B - "$elf" "$out" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0, 'dreamcast/graphics/tools')
from cook_duel_banner_font import cook, image_reader, layout
from cook_duel_guide import cook as guide
from cook_campaign_map_font import cook as atlas
raw = Path(sys.argv[1]).read_bytes()
dest = Path(sys.argv[2])
read = image_reader(raw)
guide(read, dest)
(dest/'duel_panel_layout.inc').write_text(layout(read))
(dest/'duel_banner_font.inc').write_text(cook(raw)[2])
(dest/'duel_banner_layout.inc').write_text(layout(read, banner_only=True))
if atlas(raw, dest) != "87eeaffc1dbc07d3836f798bb4145308363d2ad62c2d2416a379ea1d6170a272":
    raise ValueError("wrong map glyph atlas")
PY
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/resident.o"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_MAP \
    -DDOTR_DREAMCAST_BATTLE_WORLD -Iinclude -Isrc -ffunction-sections -fdata-sections
for name in tkcamp taku_ui taku_camp_cinema taku_camp_act taku_camp; do
    "$cc" "$@" -c "src/campaign/$name.c" -o "$out/$name.o"
done
for src in src/render/rhview.c src/render/rhgeom.c src/render/rhmath.c src/render/rhmem.c \
           src/sdk/dreamcast/vu0_vectors.c src/sdk/dreamcast/numeric.c; do
    "$cc" "$@" -DNDEBUG -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
        -c "$src" -o "$out/$(basename "$src" .c).o"
done
"$cc" "$@" -c dreamcast/tests/campaign_map_ui.c -o "$out/game.o"
"$cc" "$@" -Os -ffp-contract=off -D_arch_dreamcast -DNDEBUG \
    -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -I"$KOS_BASE/include" \
    -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks -I"$ovl" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -I"$out" dreamcast/graphics/duel_player_panel_draw.c \
    -Wa,-I"$out/UI" dreamcast/graphics/campaign_map_hud.c dreamcast/tests/campaign_map_hud.c \
    dreamcast/graphics/campaign_map_present.c dreamcast/tests/campaign_map_present.c \
    dreamcast/graphics/campaign_cinema_bars.c \
    dreamcast/graphics/duel_card_draw_pvr.c \
    "dreamcast/tests/asset_checks/sha256.c" \
    dreamcast/graphics/campaign_window_draw.c dreamcast/tests/campaign_map_packets.c \
    "$out"/*.o -lm -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *map_ui_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u error=%d\n", *(unsigned*)&checks, *(unsigned*)&failures, *(unsigned*)&first, *(int*)&error' >"$out/check.log" 2>&1
grep -q 'in map_ui_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0 error=0$' "$out/check.log"
