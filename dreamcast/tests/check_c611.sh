#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?set the selected KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/c611-XXXXXX)
python3 -B -c 'from pathlib import Path;import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(), Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -ffp-contract=off -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -D_arch_dreamcast -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -Idreamcast/math -Idreamcast/storage -Iinclude -Isrc -Idreamcast/graphics -I"$out" -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
for f in src/effect_lib/objlib.c src/render/ex3d.c src/render/rhgeom.c src/render/rhmath.c src/sdk/dreamcast/numeric.c src/sdk/dreamcast/vu0_vectors.c dreamcast/graphics/practice_c611.c dreamcast/tests/c611_compare.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f" .c).o"
done
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/c611_member.c -o "$out/ref.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -DDOTR_C611_NATIVE -c dreamcast/tests/c611_member.c -o "$out/native.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _native_frame "$out/native.o" -o "$out/root"
"${cc%gcc}nm" -u "$out/root" >"$out/imports"
grep -q '_dotr_practice_c611_frame$' "$out/imports"
if grep -Eq '_(Ex|LkInitTex2|LkAssign|sce)' "$out/imports"; then exit 1; fi
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load -ex 'break *main' -ex 'break *c611_result' -ex run -ex 'set $r15=0xf0000' -ex continue -ex 'printf "checks=%u errors=%u matched=%u clipped=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&matched,*(unsigned*)&c611_clipped_vertices' >"$out/test.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 matched=[1-9][0-9]* clipped=9$' "$out/test.log"
# If the selected game headers are available, also exercise the real palette owner.
if [ -n "${DOTR_GENERATED_HEADERS:-}" ]; then
    "$cc" "$@" -I"$ovl" -I"$DOTR_GENERATED_HEADERS" -c dreamcast/graphics/duel_window_media.c -o "$out/media.o"
    "$cc" "$@" -c dreamcast/tests/c611_palette.c -o "$out/palette.o"
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/media.o" "$out/palette.o" -lc -lgcc -o "$out/palette.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/palette.elf" -ex 'set endian little' -ex 'target sim' -ex load -ex 'break *main' -ex 'break *c611_palette_result' -ex run -ex 'set $r15=0xf0000' -ex continue -ex 'printf "palette checks=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&errors' >"$out/palette.log" 2>&1
    grep -E '^palette checks=[1-9][0-9]* errors=0$' "$out/palette.log"
fi
