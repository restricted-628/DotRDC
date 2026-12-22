#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/quad-bindings-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
for pair in b021:01E00080 b026:01E00100 c557:01E00100 \
            c500:01E00080 c505:01E00080 c512:01E00080 c600:01E00100 c605:01E00080; do
    mod=${pair%:*}
    addr=${pair#*:}
    "$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
        -fno-strict-aliasing -ffunction-sections -fdata-sections \
        -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE \
        -DDOTR_TEST_MODULE="\"mod/$mod.c\"" -DDOTR_TEST_ALIAS="${mod}_$addr" \
        -DDOTR_TEST_LOCAL="func_${addr}_$mod" -Iinclude -Isrc -I"$out" \
        -c dreamcast/tests/overlay_quad_binding.c -o "$out/$mod.o"
    "${cc%gcc}nm" "$out/$mod.o" >"$out/$mod.nm"
    grep -w "_func_${addr}_$mod" "$out/$mod.nm"
    if grep -w "_${mod}_$addr" "$out/$mod.nm"; then exit 1; fi
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/$mod.o" -lc -lgcc -o "$out/$mod.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$mod.elf" -ex 'set endian little' \
        -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_quad_result' \
        -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/$mod.log" 2>&1
    grep -Fx 'cases=12 failures=0' "$out/$mod.log"
done
