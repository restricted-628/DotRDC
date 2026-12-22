#!/bin/sh
# KOS_BASE=... sh dreamcast/tests/check_model_frame.sh [sh-elf-gcc]
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/model-frame-XXXXXXXX)
echo "$out"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Os -std=gnu17 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -Iinclude -Isrc -I"$out" -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -I"$KOS_BASE/addons/include"
"$cc" "$@" -c src/core/main.c -o "$out/main.o"
"$cc" "$@" -DDOTR_DREAMCAST_PRACTICE_ACTORS -c src/battle/szmodel.c -o "$out/model.o"
# Keep the real booking walk but let the fixture supply the load endpoint.
"${cc%gcc}ld" -EL -r --gc-sections -u _lMain_LoadModel "$out/main.o" -o "$out/load.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _SzModel_IsModelReady -u _SzModel_GetModelType \
    -u _dotr_szmodel_next_pending -u _dotr_szmodel_set_retained_motion -u _SzModel_Motion \
    -u _dotr_szmodel_actor_clips \
    -u _dotr_szmodel_advance_all -u _dotr_szmodel_clear_order_hints \
    -u _SzModel_GetAnimFrameMax -u _SzModel_GetAnimFrame -u _SzModel_SetAnimFrame \
    -u _SzModel_SetAnimSpeed -u _SzModel_GetAnimFrameParam -u _SzModel_SetAnimFrameParam \
    -u _SzModel_GetMaxOT -u _SzModel_SetMaxOT "$out/model.o" -o "$out/steps.o"
"$cc" "$@" dreamcast/tests/model_frame.c "$out/load.o" "$out/steps.o" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/guest.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/guest.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *model_frame_done' -ex run -ex 'set $r15=0x700000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in model_frame_done' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
