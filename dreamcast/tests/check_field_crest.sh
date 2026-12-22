#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?set the selected KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/field-crest-XXXXXX)
python3 -B -c 'from pathlib import Path;import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(), Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -ffp-contract=off -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -D_arch_dreamcast -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -Idreamcast/math -Idreamcast/storage -Iinclude -Isrc -Idreamcast/graphics -I"$out" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for f in src/effect_lib/objlib.c src/render/ex3d.c src/render/rhgeom.c src/render/rhmath.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c src/effect_lib/lk.c dreamcast/graphics/practice_c513.c dreamcast/graphics/practice_c604_numeral.c dreamcast/tests/overlay_sim_assert.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f" .c).o"
done
member=${FAN_MEMBER:-514}
case "$member" in
    514) imported=_dotr_practice_c514_fan ;;
    531|532) imported=_dotr_practice_board_fan ;;
    *) exit 2 ;;
esac
set -- "$@" "-DFAN_MEMBER=$member"
"$cc" "$@" -c dreamcast/tests/field_crest_compare.c -o "$out/test.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/field_crest_member.c -o "$out/ref.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE "-DDOTR_C${member}_NATIVE" -c dreamcast/tests/field_crest_member.c -o "$out/native.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _native_frame "$out/native.o" -o "$out/root"
test "$("${cc%gcc}nm" -u "$out/root" | awk '{print $NF}')" = "$imported"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load -ex 'break *main' -ex 'break *crest_result' -ex run -ex 'set $r15=0xf0000' -ex continue -ex 'printf "checks=%u errors=%u full=%u partial=%u empty=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&full,*(unsigned*)&partial,*(unsigned*)&empty' >"$out/test.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 full=[1-9][0-9]* partial=[1-9][0-9]* empty=[1-9][0-9]*$' "$out/test.log"
