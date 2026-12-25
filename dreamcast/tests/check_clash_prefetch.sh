#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the game SDK}"
out=$(mktemp -d build/dreamcast/clash-XXXXXXXX)
p=${1:?overlay package root}
base=$(sed -n 's/.*\.base = (void \*)\(0x[0-9a-f]*\)u,.*/\1/p' "$p/package/dco_project.c")
sh-elf-gcc -ml -m4-single -std=gnu17 -O2 -ffunction-sections -D_arch_dreamcast \
    -Iinclude -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" -DNDEBUG -ffreestanding -fdata-sections -DDOTR_SHARED_WINDOW_BYTES=20480 \
    -I"$p/package" -I"$p/afs" -I"$KOS_BASE/addons/libOVL" -DCLASH_FILE="\"$p/afs/DATA/CMODULE.AFS\"" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--defsym,_dotr_shared_exec_start=$base,--defsym,_dotr_shared_exec_end=$base+20480 \
    dreamcast/tests/clash_prefetch.c "$p/package/dco_project.c" "$p/afs/dotr_overlay_afs.generated.c" \
    "$KOS_BASE/addons/libOVL/package.c" -lc -lgcc -o "$out"/clash.elf
sh-elf-gdb -nx -q -batch "$out"/clash.elf -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *finished' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/check.log" 2>&1
grep 'in finished' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0$' "$out/check.log"

# Test the real manager's separate package and audio ownership with delayed callbacks.
sh-elf-gcc -ml -m4-single -std=gnu17 -Os -ffreestanding -ffunction-sections -fdata-sections \
    -D_arch_dreamcast -DDOTR_DREAMCAST -Iinclude -Isrc -Idreamcast/effects -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/libOVL" \
    -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" \
    dreamcast/tests/effect_demand.c \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/demand.elf"
sh-elf-gdb -nx -q -batch "$out/demand.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *demand_done' -ex run -ex 'set $r15=0x700000' -ex continue \
    -ex 'printf "checks=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&errors' >"$out/demand.log" 2>&1
grep 'in demand_done' "$out/demand.log"
grep -E '^checks=[1-9][0-9]* errors=0$' "$out/demand.log"
