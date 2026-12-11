#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/file-kind-XXXXXX)
# Compile the real queue, including the selected exact-range admission path.
"$cc" -ml -m4-single -std=gnu17 -O2 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_SECTL_AFS \
    -Iinclude -Isrc dreamcast/tests/file_request_kind.c \
    -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_file_kind_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/test.log" 2>&1
grep -Fx "cases=23 failures=0" "$out/test.log"
