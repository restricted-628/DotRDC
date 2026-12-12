#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/flare-XXXXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Os -std=gnu17 -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -ffp-contract=off -D_arch_dreamcast -D_arch_sub_pristine -D__DREAMCAST__ \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out" -Idreamcast/graphics \
    -Idreamcast/math -Idreamcast/storage -I"$KOS_BASE/include" \
    -I"$KOS_BASE/kernel/arch/dreamcast/include" -isystem "$KOS_BASE/addons/include"
for id in 10 59 172; do
    "$cc" "$@" -O0 -DREFERENCE=$id -c dreamcast/tests/flare_reference.c -o "$out/ref$id.o"
done
for file in src/battle/szeffect.c src/effect_lib/shfx.c dreamcast/graphics/battle_flare.c \
            dreamcast/tests/flare_compare.c; do
    "$cc" "$@" -c "$file" -o "$out/$(basename "$file" .c).o"
done
"$cc" "$@" -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 \
    -Wl,--wrap=ShFx_Vec2Mat,--wrap=SzEffect_GetRef2,--wrap=SzEffect_GetFrom,--wrap=SzEffect_GetTarget \
    "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *flare_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks,*(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -E '^checks=[1-9][0-9]+ failures=0$' "$out/run.log"
