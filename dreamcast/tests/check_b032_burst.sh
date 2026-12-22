#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
modules=${2:?supply directory of original NTSC-U .mwo files}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/b032-burst-XXXXXX)
python3 -B dreamcast/effect_tables.py "$modules" "$out/tables.S"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O2 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
"$cc" "$@" -c src/effect_lib/shfx.c -o "$out/shfx.o"
"$cc" "$@" -c src/sdk/dreamcast/game_runtime.c -o "$out/rng.o"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" dreamcast/tests/b032_burst.c "$out/shfx.o" \
    "$out/rng.o" "$out/tables.S" -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_b032_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "refs=%u failures=%u\n", *(unsigned int*)&refs, *(unsigned int*)&failures' >"$out/test.log" 2>&1
grep -Fx "refs=3 failures=0" "$out/test.log"
"$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" dreamcast/tests/c560_trail.c \
    "$out/rng.o" "$out/tables.S" -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 -lc -lgcc -o "$out/trail.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/trail.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_c560_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "projections=%u failures=%u\n", *(unsigned int*)&projections, *(unsigned int*)&failures' >"$out/trail.log" 2>&1
grep -Fx "projections=20 failures=0" "$out/trail.log"
