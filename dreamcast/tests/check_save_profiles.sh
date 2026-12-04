#!/bin/sh
# With a third argument (mkdcdisc), also build a BIOS guest with the sourced KOS.
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
mkdc=${3:-}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/save-profiles-XXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
# Independent section/word read of all original deck IDs, not the emitted data.
python3 - "$elf" "$out/profile_oracle.h" <<'PY'
from pathlib import Path
import struct,sys
elf=Path(sys.argv[1]).read_bytes()
shoff,=struct.unpack_from('<I',elf,32)
stride,n=struct.unpack_from('<HH',elf,46)
for i in range(n):
    _,kind,_,base,off,size,*_=struct.unpack_from('<10I',elf,shoff+i*stride)
    if kind==1 and base<=0x2d0970<=base+size-51*41*2:
        words=struct.unpack_from('<2091H',elf,off+0x2d0970-base)
        break
else: raise ValueError('missing retail decks')
h=2166136261
for word in words:
    for b in (word&255,(word>>8)&15): h=((h^b)*16777619)&0xffffffff
Path(sys.argv[2]).write_text(f'#define DECK_HASH {h}u\n')
PY
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
for f in "$out/resident.S" src/system/szdata.c src/render/rhmem.c dreamcast/tests/save_profiles.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/sim.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/sim.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_profiles_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/sim.log" 2>&1
grep -Fx 'cases=30 failures=0' "$out/sim.log"
if [ -n "$mkdc" ]; then
    "$cc" "$@" -DDOTR_PROFILE_DISC -c dreamcast/tests/save_profiles.c -o "$out/disc.o"
    kos-cc -Wl,--gc-sections "$out/disc.o" "$out/szdata.c.o" "$out/resident.S.o" "$out/rhmem.c.o" -o "$out/guest.elf"
    "$mkdc" -N -n "DotRDC game profiles" -e "$out/guest.elf" -o "$out/guest.cdi"
fi
