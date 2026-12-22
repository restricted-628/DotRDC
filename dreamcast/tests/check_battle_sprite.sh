#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?set the selected KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/battle-sprite-XXXXXX)
python3 -B -c 'from pathlib import Path;import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(), Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -ffp-contract=off -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -Idreamcast/graphics -I"$out" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for f in src/effect_lib/objlib.c src/render/ex3d.c src/render/rhgeom.c src/render/rhmath.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c dreamcast/graphics/battle_sprite.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f" .c).o"
done
"$cc" "$@" -c dreamcast/tests/battle_sprite.c -o "$out/test.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/b272_sprite_member.c -o "$out/ref.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_B272_NATIVE_SPRITE -c dreamcast/tests/b272_sprite_member.c -o "$out/native.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _native_sprite "$out/native.o" -o "$out/root"
test "$("${cc%gcc}nm" -u "$out/root" | awk '$NF!="_memcpy" && $NF!="_memset" && $NF!~/^___movmemSI[0-9]+_i4$/ {print $NF}')" = _dotr_battle_sprite_record
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load -ex 'break *main' -ex 'break *sprite_result' -ex run -ex 'set $r15=0xf0000' -ex continue -ex 'printf "checks=%u errors=%u shown=%u hidden=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&shown,*(unsigned*)&hidden' >"$out/test.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 shown=[1-9][0-9]* hidden=[1-9][0-9]*$' "$out/test.log"
