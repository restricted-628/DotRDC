#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?set the selected KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/c523-XXXXXX)
python3 -B -c 'from pathlib import Path;import sys;sys.path.insert(0,"dreamcast");from resident_names import emit;emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -ffp-contract=off \
  -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -I"$out" \
  -DDOTR_DREAMCAST_PRACTICE_C523 -DNDEBUG -D_arch_dreamcast -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
  -I"$KOS_BASE/addons/include" -I"$ovl" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
pvr="$KOS_BASE/kernel/arch/dreamcast/hardware/pvr"
for src in dreamcast/tests/c523_packets.c dreamcast/graphics/practice_flame.c dreamcast/graphics/practice_c557.c \
    dreamcast/graphics/practice_c603.c src/effect_lib/lk.c "$pvr/pvr_prim.c" "$pvr/pvr_texture.c" "$pvr/pvr_texture_layout.c"; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
for build in reference523 native523; do
    flag=
    if test "$build" = native523; then flag=-DDOTR_C523_NATIVE; fi
    "$cc" "$@" $flag -DDOTR_DREAMCAST_MODULE -DSTEP="$build" -x c -c - -o "$out/$build.o" <<'WRAPPER'
#include "mod/c523.c"
int STEP(void *work,int mode) { return func_01E00E10_c523((s32)work,mode); }
WRAPPER
done
"${cc%gcc}ld" -EL -r --gc-sections -u _native523 "$out/native523.o" -o "$out/root"
"${cc%gcc}nm" -u "$out/root" >"$out/imports"
grep -q '_dotr_practice_flame_emit$' "$out/imports"
if grep -Eq '_(Ex|LkAssign|LkInitTex|SzText_LoadRequest)' "$out/imports"; then exit 1; fi
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load -ex 'break *main' \
  -ex 'break *c523_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
  -ex 'printf "checks=%u errors=%u first=%u visible=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first_error,*(unsigned*)&tested' >"$out/test.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 first=0 visible=1524$' "$out/test.log"
