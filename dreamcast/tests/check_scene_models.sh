#!/bin/sh
# Both real game visitors with controlled lighting, model and packet endpoints.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?point KOS_BASE at the selected SDK}"
elf=${1:?original NTSC-U ELF}
cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/scene-models-XXXXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/data.o"
set -- -ml -m4-single -std=gnu17 -ffreestanding -fno-strict-aliasing -ffp-contract=off \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out" -ffunction-sections -fdata-sections
"$cc" "$@" -O0 -c src/battle/szbattle.c -o "$out/battle.obj"
"${cc%gcc}objcopy" --weaken-symbol=_dotr_battle_capture_mirror "$out/battle.obj" "$out/battle.o"
"$cc" "$@" -O0 -c src/campaign/taku_camp.c -o "$out/campaign.obj"
"${cc%gcc}objcopy" --weaken-symbol=_Taku_Camp_3D_LeaderModel "$out/campaign.obj" "$out/campaign.o"
"$cc" "$@" -O0 -Dmain=stage_control -c dreamcast/tests/stage_capture.c -o "$out/stage_edges.o"
"$cc" "$@" -O0 -Dmain=map_control -c dreamcast/tests/campaign_map.c -o "$out/map_edges.o"
"$cc" "$@" -Os -DNDEBUG -D_arch_dreamcast -Idreamcast/math -Idreamcast/graphics -Idreamcast/storage \
    -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections dreamcast/tests/scene_models.c \
    dreamcast/graphics/scene_models.c "$KOS_BASE/addons/libpvr/src/pvr_frustum.c" \
    "$out"/*.o -lm -lc -lgcc -o "$out/guest.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/guest.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *scene_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "cases=%u failed=%u first_line=%u\n", *(unsigned*)&cases, *(unsigned*)&failed, *(unsigned*)&first_line' >"$out/run.log" 2>&1
grep -E '^cases=[1-9][0-9]* failed=0 first_line=0$' "$out/run.log"
