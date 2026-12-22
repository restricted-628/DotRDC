#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/overlay-nodes-XXXXXX); echo "$out"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -Iinclude -Isrc -I"$out"
"$cc" "$@" -c src/sdk/dreamcast/numeric.c -o "$out/numeric.o"
"$cc" "$@" -c src/sdk/dreamcast/game_runtime.c -o "$out/runtime.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c src/effect_lib/objlib.c -o "$out/objlib.o"
for m in B515 B595; do
   "$cc" "$@" -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE -DDOTR_$m \
        -c dreamcast/tests/overlay_node_callbacks.c -o "$out/$m.o"
   "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        "$out/$m.o" "$out/numeric.o" "$out/runtime.o" "$out/objlib.o" -lc -lgcc -o "$out/$m.elf"
   "${cc%gcc}gdb" -nx -q -batch "$out/$m.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex 'break *node_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/$m.log" 2>&1
   grep -Ex 'cases=[1-9][0-9]+ failures=0' "$out/$m.log"
done
