#!/bin/sh
# Run from the game root after sourcing the SDK environment.
set -eu
: "${KOS_BASE:?source the matching SDK environment first}"
if [ "$#" != 3 ]; then
    echo "usage: $0 baseline-compile original-MONSTER.AFS compact-compile" >&2
    exit 2
fi
out=$(mktemp -d build/dreamcast/compact-check-XXXXXXXX)
"${HOST_CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$KOS_BASE/addons/libVQ" \
    dreamcast/tests/actor_vq_repair.c dreamcast/storage/tools/actor_vq.c -o "$out/edge-check"
"$out/edge-check"
python3 -B dreamcast/tests/check_compact_monsters.py "$@" "$KOS_BASE" "$out/blocks.bin"
(
cd "$out"
sh-elf-objcopy -I binary -O elf32-shl -B sh \
    --rename-section .data=.rodata,alloc,load,readonly,data,contents \
    --redefine-sym _binary_blocks_bin_start=_blocks \
    --redefine-sym _binary_blocks_bin_end=_blocks_end blocks.bin blocks.o
)
sh-elf-gcc -ml -m4-single -Os -std=gnu17 -ffreestanding -fdata-sections -ffunction-sections \
    -Idreamcast/storage -Idreamcast/graphics -I"$KOS_BASE/addons/include" -nostdlib \
    -Wl,-e,_main,-Ttext,0x1000,--gc-sections dreamcast/tests/actor_block.c "$out/blocks.o" \
    "$KOS_BASE/addons/lib/dreamcast/libLZ4.a" dreamcast/tests/overlay_sim_assert.c \
    "$KOS_BASE/addons/lib/dreamcast/libsh4zam.a" -lc -lgcc -o "$out/blocks.elf"
sh-elf-gdb -nx -q -batch "$out/blocks.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *finished' -ex run -ex 'set $r15=0xc00000' \
    -ex continue -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' \
    > "$out/sim.log" 2>&1
grep '^checks=' "$out/sim.log"
grep -Eq '^checks=(1[5-9]|20) failures=0$' "$out/sim.log"
