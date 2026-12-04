#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/jitter-sprites-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
for mod in b020 b038; do
    "$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
        -fno-strict-aliasing -ffunction-sections -fdata-sections \
        -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE \
        -DDOTR_TEST_MODULE="\"mod/$mod.c\"" -DDOTR_TEST_UV_MODES=8 \
        -DDOTR_TEST_DRAW="func_01E00920_$mod" -DDOTR_TEST_OBJ="Obj_${mod}_01E00920" \
        -DDOTR_TEST_ANIM="Anim_${mod}_01E00920" -Iinclude -Isrc -I"$out" \
        -c dreamcast/tests/jitter_sprite.c -o "$out/$mod.o"
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/$mod.o" -lc -lgcc -o "$out/$mod.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$mod.elf" -ex 'set endian little' \
        -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_jitter_result' \
        -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/$mod.log" 2>&1
    grep -Fx 'cases=27 failures=0' "$out/$mod.log"
done
