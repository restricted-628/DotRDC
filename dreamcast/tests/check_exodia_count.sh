#!/bin/sh
# Link the selected game objects, including each AI's real count entry.
set -eu
cd "$(dirname "$0")/../.."
build=${1:?pass a shared-window compile directory}
out=$(mktemp -d build/dreamcast/exodia-count-XXXXXXXX)
echo "$out"
sh-elf-gcc -ml -m4-single -Os -ffreestanding -ffunction-sections -fdata-sections \
    dreamcast/tests/exodia_count.c "$build/src/rules/ta_effects_3.o" \
    "$build/src/ai/default.o" "$build/src/ai/seto.o" "$build/src/ai/jasper_dice.o" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/count.elf"
sh-elf-gdb -nx -q -batch "$out/count.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n", *(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' \
    -ex 'x/4uw &bad' >"$out/run.log" 2>&1
tail -2 "$out/run.log"
grep -qx 'checks=224 failures=0 first=0' "$out/run.log"
