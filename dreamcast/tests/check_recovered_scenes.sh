#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/recovered-scenes-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
# Constant start mode drops the unrelated drawing branch. Never satisfy
# unused update/render imports with dummy definitions.
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O2 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
"$cc" "$@" -c src/sdk/dreamcast/game_runtime.c -o "$out/runtime.o"
for name in b150_start b058_ribbon; do
    case $name in
        b150_start) counter=calls; expected=9;;
        b058_ribbon) counter=quads; expected=49;;
    esac
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" "dreamcast/tests/$name.c" "$out/runtime.o" \
        -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 -lc -lgcc -o "$out/$name.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$name.elf" -ex 'set endian little' -ex 'target sim' \
        -ex load -ex 'break *main' -ex "break *dotr_${name%_*}_result" -ex run -ex 'set $r15=0xf0000' \
        -ex continue -ex "printf \"$counter=%u failures=%u\\n\", *(unsigned int*)&$counter, *(unsigned int*)&failures" >"$out/$name.log" 2>&1
    grep -Fx "$counter=$expected failures=0" "$out/$name.log"
done
