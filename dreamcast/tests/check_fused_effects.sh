#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?source the matching SDK first}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/fused-effects-XXXXXXXX)
echo "$out"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -Os -ffp-contract=off -fwrapv \
    -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_FUSED_TRS -DNDEBUG \
    -Iinclude -Isrc -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for f in src/render/dotr_model_placement src/effect_lib/objlib src/effect_lib/lk \
         src/render/rhgeom src/render/rhmath dreamcast/tests/fused_effects; do
    sh-elf-gcc "$@" -fstack-usage -c "$f.c" -o "$out/${f##*/}.o"
done
sh-elf-objdump -d "$out/dotr_model_placement.o" >"$out/disasm"
grep -q 'fsca' "$out/disasm"
grep -q 'ftrv' "$out/disasm"
sh-elf-gcc -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out"/*.o -lc -lgcc -o "$out/check.elf"
sh-elf-gdb -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *effect_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'cases=133 failures=0' "$out/run.log"
