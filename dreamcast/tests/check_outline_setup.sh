#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}"); modules=${2:?supply NTSC-U modules directory}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/outline-XXXXXX)
echo "$out"
python3 -B dreamcast/effect_tables.py "$modules" "$out/tables.S"
python3 -B -c 'import sys; from pathlib import Path; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(), Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
"$cc" "$@" -c "$out/tables.S" -o "$out/tables.o"
"$cc" "$@" -c src/effect_lib/lk.c -o "$out/lk.o"
"$cc" "$@" -c src/sdk/dreamcast/game_runtime.c -o "$out/runtime.o"
for module in c601 c604; do
    python3 - "$modules/$module.mwo" "$out/outline-points.inc" <<'PY'
from pathlib import Path
import struct,sys
src,dst=map(Path,sys.argv[1:])
off={'c601':0x3180,'c604':0x4500}[src.stem]
words=struct.unpack_from('<64f',src.read_bytes(),off)
dst.write_text(''.join('{'+','.join('{'+','.join(v.hex()+'f' for v in words[i:i+4])+'}' for i in range(base,base+32,4))+'},\n' for base in (0,32)))
PY
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE -DOUTLINE_MODULE="\"mod/$module.c\"" \
       -DOUTLINE_SETUP="func_01E00120_$module" -c dreamcast/tests/outline_setup.c -o "$out/$module.o"
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/$module.o" \
       "$out/tables.o" "$out/lk.o" "$out/runtime.o" -lc -lgcc -o "$out/$module.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$module.elf" -ex 'set endian little' -ex 'target sim' -ex load \
       -ex 'break *main' -ex 'break *dotr_outline_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
       -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/$module.log" 2>&1
    grep -Fx 'cases=72 failures=0' "$out/$module.log"
done
