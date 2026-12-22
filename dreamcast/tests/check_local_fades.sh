#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
scope=${2:-packet}
case "$scope" in packet|module) ;; *) exit 2 ;; esac
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/local-fades-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding \
    -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for src in src/effect_lib/shfx.c src/render/exprim.c src/sdk/dreamcast/numeric.c; do
    "$cc" "$@" -c "$src" -o "$out/$(basename "$src" .c).o"
done
for item in b173:01E01B20 b439:01E026E0; do
    mod=${item%:*}; addr=${item#*:}
    case "$mod" in b173) shape=337 ;; b439) shape=310 ;; esac
    source="-DDOTR_FADE_SOURCE=\"dreamcast/fade_$shape.inc\""
    if [ "$scope" = module ]; then source="-DDOTR_FADE_MODULE=\"mod/$mod.c\""; fi
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE -DExSortPrim=dotr_capture_sort -I"$out" "$source" \
        "-DDOTR_FADE_ENTRY=func_${addr}_$mod" -c dreamcast/tests/module_fade.c -o "$out/$mod.o"
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        "$out/$mod.o" "$out/shfx.o" "$out/exprim.o" "$out/numeric.o" -lc -lgcc -o "$out/$mod.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$mod.elf" -ex 'set endian little' \
        -ex 'target sim' -ex load -ex 'break *main' -ex 'break *dotr_fade_result' \
        -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/$mod.log" 2>&1
    grep -Fx 'cases=1024 failures=0' "$out/$mod.log"
done
