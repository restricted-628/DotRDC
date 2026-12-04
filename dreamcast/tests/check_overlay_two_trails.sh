#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
build=${1:?sectioned SH-4 catalogue}
cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/two-trails-XXXXXX)
echo "$out"
# Expose the local callback in a test copy; the game and archive stay unchanged.
"${cc%gcc}objcopy" --globalize-symbol=_func_01E04A90_b847 "$build/src/mod/b847.o" "$out/overlay.o"
"$cc" -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing -DDOTR_DREAMCAST \
    -DDOTR_DREAMCAST_GAME -Iinclude -I"$build" -c dreamcast/tests/overlay_two_trails.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/test.o" "$out/overlay.o" "$build/src/effect_lib/objlib.o" -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *trail_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%d failures=%d first_bad=%d\n", *(int*)&checks, *(int*)&failures, *(int*)&first_bad' >"$out/run.log" 2>&1
grep -Ex 'checks=7350 failures=0 first_bad=0' "$out/run.log"
