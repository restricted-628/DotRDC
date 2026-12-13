#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/face-slots-XXXXXX)
check_variant() {
    variant=$1
    expected=$2
    shift 2
    "$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
        -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME "$@" -Iinclude -Isrc \
        -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections src/game/shface.c src/game/shanime.c \
        dreamcast/tests/face_slots.c -lc -lgcc -o "$out/$variant.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$variant.elf" -ex 'set endian little' -ex 'target sim' \
        -ex load -ex 'break *main' -ex 'break *dotr_face_result' -ex run \
        -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/$variant.log" 2>&1
    grep -Fx "cases=$expected failures=0" "$out/$variant.log"
}
check_variant native 40
check_variant legacy 114 -DDOTR_DC_LEGACY_SCREEN_TEST
