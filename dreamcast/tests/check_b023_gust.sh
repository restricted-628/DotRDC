#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?set the selected KOS SDK}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/b023-XXXXXX)
python3 -B -c 'from pathlib import Path;import sys;sys.path.insert(0,"dreamcast");from resident_names import emit;emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -ffp-contract=off -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -Idreamcast/graphics -I"$out" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
set -- "$@" -DNDEBUG -D_arch_dreamcast -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include"
pvr="$KOS_BASE/kernel/arch/dreamcast/hardware/pvr"
for f in src/effect_lib/shfx.c src/render/ex3d.c src/render/rhgeom.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c dreamcast/graphics/battle_gust.c dreamcast/graphics/b023_material.c dreamcast/tests/b023_gust.c "$pvr/pvr_prim.c" "$pvr/pvr_texture.c" "$pvr/pvr_texture_layout.c"; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f" .c).o"
done
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_COMPARE_RETAIL_GUST -c dreamcast/tests/b023_gust_member.c -o "$out/ref.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_B023_NATIVE_GUST -c dreamcast/tests/b023_gust_member.c -o "$out/native.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _native_gust_step "$out/native.o" -o "$out/root"
"${cc%gcc}nm" -u "$out/root" >"$out/imports"
grep -q '_dotr_battle_gust_record$' "$out/imports"
if grep -Eq '_(Ex|ShFx_Set(UV|Tex)|SzText_LoadRequest)' "$out/imports"; then exit 1; fi
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load -ex 'break *main' -ex 'break *gust_result' -ex run -ex 'set $r15=0xf0000' -ex continue -ex 'printf "checks=%u errors=%u matched=%u excess=%u mutated=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&matched,*(unsigned*)&extra,*(unsigned*)&tail_changed' >"$out/test.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 matched=[1-9][0-9]* excess=4690 mutated=[1-9][0-9]*$' "$out/test.log"
