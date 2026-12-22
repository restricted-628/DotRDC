#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/battle-world-XXXXXXXX)
echo "$out"
dc=$KOS_BASE/kernel/arch/dreamcast
pvr=$dc/hardware/pvr
graphics=$pvr
if test -d "$KOS_BASE/addons/libPVR/src"; then graphics=$KOS_BASE/addons/libPVR/src; fi
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -ffp-contract=off -D_arch_dreamcast -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -DDOTR_DREAMCAST_FIRST_PRACTICE -DDOTR_DREAMCAST_BATTLE_WORLD -DDOTR_DREAMCAST_BATTLE_POOL -DDOTR_BATTLE_FLARE_OWNER -DNDEBUG \
    -Iinclude -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$dc/include" \
    -I"$ovl" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for name in battle_shadow battle_world practice_actor_frame; do
    "$cc" "$@" -Wall -Wextra -Werror -c "dreamcast/graphics/$name.c" -o "$out/$name.o"
done
"$cc" "$@" dreamcast/tests/battle_world.c "$out/battle_shadow.o" "$out/battle_world.o" \
    "$out/practice_actor_frame.o" dreamcast/graphics/retained_field.c \
    "$pvr/pvr_prim.c" "$graphics/pvr_frustum.c" "$pvr/pvr_texture.c" "$pvr/pvr_texture_layout.c" \
    -Wl,--wrap=pvr_txr_surface_begin_render -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -lm -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *world_result' -ex run -ex 'set $r15=0x300000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in world_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
"$cc" "$@" dreamcast/tests/actor_tint_budget.c -nostdlib \
    -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/budget.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/budget.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *budget_result' -ex run -ex 'set $r15=0x300000' -ex continue \
    -ex 'printf "checks=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&errors' \
    >"$out/budget.log" 2>&1
grep -q 'in budget_result' "$out/budget.log"
grep -E '^checks=[1-9][0-9]* errors=0$' "$out/budget.log"
