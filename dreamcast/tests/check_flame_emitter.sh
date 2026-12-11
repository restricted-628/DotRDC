#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/flame-emitter-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -fno-strict-aliasing \
    -ffp-contract=off -ffunction-sections -fdata-sections -DDOTR_DREAMCAST \
    -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
"$cc" "$@" -c src/effect_lib/lk.c -o "$out/lk.o"
"$cc" "$@" -c dreamcast/graphics/practice_flame.c -o "$out/flame.o"
for member in 503 545; do
    if [ "$member" = 503 ]; then flags=0x85; count=16; else flags=0x81; count=8; fi
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE -DTEST_FLAGS="$flags" -DTEST_COUNT="$count" \
        -DDOTR_REF_DRAW="func_01E00120_c$member" -DDOTR_TEST_MODULE="\"mod/c$member.c\"" \
        -c dreamcast/tests/flame_emitter.c -o "$out/reference.o"
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        "$out/reference.o" "$out/flame.o" "$out/lk.o" -lc -lgcc -o "$out/compare.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/compare.elf" -ex 'set endian little' \
        -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_flame_result' \
        -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "checks=%u errors=%u\n", *(unsigned int*)&checks, *(unsigned int*)&errors' >"$out/$member.log" 2>&1
    grep -Ex 'checks=[1-9][0-9]* errors=0' "$out/$member.log"
done
