#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?source the matching SDK environment first}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/vmu-lz4-XXXXXXXX)
echo "$out"
# Only pull in the package and CRC implementations, not KOS's allocator.
(cd "$out" && sh-elf-ar x "$KOS_BASE/lib/dreamcast/libkallisti.a" vmu_pkg_codec.o net_crc.o)
sh-elf-gcc -ml -m4-single -O2 -std=gnu17 -ffunction-sections -fdata-sections \
    -D_arch_dreamcast -DDOTR_DREAMCAST -Iinclude -I"$KOS_BASE/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=malloc,--wrap=aligned_alloc,--wrap=free \
    dreamcast/tests/vmu_lz4.c src/sdk/dreamcast/save.c "$out"/vmu_pkg_codec.o "$out"/net_crc.o \
    "$KOS_BASE/addons/lib/dreamcast/libLZ4.a" dreamcast/tests/overlay_sim_assert.c \
    "$KOS_BASE/addons/lib/dreamcast/libsh4zam.a" -lc -lgcc -o "$out/test.elf"
sh-elf-gdb -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *codec_done' -ex run -ex 'set $r15=0x300000' -ex continue \
    -ex 'printf "checks=%u failures=%u state=%u peak=%u blocks=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&state_bytes,*(unsigned*)&peak,*(unsigned*)&compressed_blocks' \
    -ex 'printf "collection blocks (1/3/9 copies) = %u/%u/%u\n",((unsigned*)&collection_blocks)[0],((unsigned*)&collection_blocks)[1],((unsigned*)&collection_blocks)[2]' \
    >"$out/sim.log" 2>&1
grep '^collection blocks' "$out/sim.log"
grep '^checks=' "$out/sim.log"
grep -q 'Breakpoint 2, .*codec_done' "$out/sim.log"
grep -Eq '^checks=[1-9][0-9]* failures=0 state=[1-9]' "$out/sim.log"
