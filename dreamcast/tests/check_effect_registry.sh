#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/effect-registry-XXXXXX)
"$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O2 -ffreestanding \
    -fno-strict-aliasing -ffunction-sections -fdata-sections -DDOTR_DREAMCAST \
    -DDOTR_DREAMCAST_GAME -Iinclude -Isrc src/battle/szeffect.c \
    dreamcast/tests/effect_registry.c -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 \
    -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_registry_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -E '^checks=[1-9][0-9]* failures=0$' "$out/run.log"
