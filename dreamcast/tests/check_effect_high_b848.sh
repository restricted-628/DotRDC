#!/bin/sh
# Usage: sh check_effect_high_b848.sh /path/to/modules [sh-elf-gcc]
set -eu
cd "$(dirname "$0")/../.."
modules=${1:?original NTSC-U modules directory required}
cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/effect-high-XXXXXX)
python3 -B dreamcast/effect_tables.py "$modules" "$out/tables.S"
"$cc" -ml -m4-single -c "$out/tables.S" -o "$out/tables.o"
python3 -B dreamcast/tests/check_effect_high_tables.py "$modules" --object "$out/tables.o"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
"$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE -Iinclude -Isrc -I"$out" \
    -ffunction-sections -fdata-sections -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 \
    dreamcast/tests/effect_high_b848.c "$out/tables.o" -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *b848_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "shots=%u failures=%u\n", *(unsigned int*)&shots,*(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'shots=3 failures=0' "$out/run.log"
