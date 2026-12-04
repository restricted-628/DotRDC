#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/campaign-poly-XXXXXX); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B - "$elf" "$out/poly_oracle.h" <<'PY'
from pathlib import Path
import struct,sys
sys.path.insert(0,'dreamcast')
from effect_entries import image_reader
read=image_reader(Path(sys.argv[1]).read_bytes())
# Each angular step falls directly on a retail quarter-table sample.
quarter=[struct.unpack('<f',read(0x294050+128*n*4,4))[0] for n in range(9)]
def radial(n):
    n%=32
    if n in (0,16): return 0
    v=5*quarter[min(n%16,16-n%16)]*(-1 if n>16 else 1)
    return struct.unpack('<I',struct.pack('<f',v))[0]
def row(words): return '{'+','.join(hex(x)+'u' for x in words)+'}'
place=struct.unpack('<3I',read(0x298ba0,12))
Path(sys.argv[2]).write_text('static const u32 ring[32][2]={'+','.join(
    row((radial(n+8),radial(n))) for n in range(32))+'};\nstatic const u32 retail_place[3]='+row(place)+';\n')
PY
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
for f in src/campaign/taku_camp_act.c src/campaign/taku_ui.c src/render/rhmath.c dreamcast/tests/campaign_poly.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/resident.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *campaign_poly_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first_offset=%u first_pass=%u\n", *(unsigned*)&checks, *(unsigned*)&failures, *(unsigned*)&first_offset, *(unsigned*)&first_pass' >"$out/run.log" 2>&1
grep -Fx 'checks=4189 failures=0 first_offset=0 first_pass=0' "$out/run.log"
