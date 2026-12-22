#!/bin/sh
# Usage: sh dreamcast/tests/check_resident_cpu.sh COMPILE_DIR/startup-...
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?source the matching SDK first}"
link=${1:?shared-window release link directory}
src=$link/../src
out=$(mktemp -d build/dreamcast/resident-cpu-XXXXXXXX)
echo "$out"
sh-elf-gcc -ml -m4-single -std=gnu17 -Os -DNDEBUG -ffreestanding -ffp-contract=off \
    -fno-strict-aliasing -ffunction-sections -fdata-sections -Iinclude \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--defsym=_memcpy=_shz_memcpy,--defsym=_memmove=_shz_memmove,--defsym=_memset=_shz_memset \
    dreamcast/tests/resident_cpu.c "$src/ai/joey.o" "$src/ai/talogic.o" "$src/ai/necromancer.o" \
    "$src/render/rhgeom.o" "$src/render/rhmem.o" "$src/sdk/dreamcast/vu0_vectors.o" \
    "$src/sdk/dreamcast/numeric.o" "$link/shz_mem_release.o" \
    "$KOS_BASE/addons/lib/dreamcast/libsh4zam.a" -lm -lc -lgcc -o "$out/check.elf"
sh-elf-gdb -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *cpu_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "checks=%u failures=%u first=%u\n", *(unsigned *)&checks, *(unsigned *)&failures, *(unsigned *)&first' \
    >"$out/run.log" 2>&1
tail -1 "$out/run.log"
grep -Eq '^checks=[1-9][0-9]* failures=0 first=0$' "$out/run.log"
