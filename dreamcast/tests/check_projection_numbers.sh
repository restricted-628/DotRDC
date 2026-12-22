#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdc=${2:-}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/projection-numbers-XXXXXX)
echo "$out"
python3 -B - "$out" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0,'dreamcast')
from resident_names import emit
out=Path(sys.argv[1])
emit(Path.cwd(),out/'dotr_resident_aliases.generated.h')
# Independent integer rounding, including the retail intermediate binary64
# addition at 001a1fd4. The OR at 001a1f5c does not clear low bits.
def rounded(n,precision):
    d=1<<max(0,n.bit_length()-precision)
    q,r=divmod(n,d)
    return (q+int(2*r>d or (2*r==d and q%2!=0)))*d
def bits(n):
    if not n: return 0
    n=rounded(n,24)
    e=n.bit_length()-1
    q=n>>(e-23) if e>=23 else n<<(23-e)
    return (e+127)<<23 | (q-(1<<23))
def retail(n):
    half=(n>=1<<63)
    if half: n=n>>1 | (n&1)
    if n>=1<<53 and n&2047: n|=2048
    return bits(rounded(n,53)<<half)
cases={0,0xffffff,0xffffffff,2**64-1}
for e in range(64):
    step=1<<max(0,e-23)
    for mant in (0,1,3,0x412345,0x7ffffe):
        for delta in (-1,0,1,step//2-1,step//2,step//2+1):
            n=(1<<e)+mant*step+delta
            if 0<=n<1<<64: cases.add(n)
assert sum(retail(n)!=bits(n) for n in cases)==33
(out/'depth-cases.inc').write_text(''.join('{0x%xULL,0x%08xu},\n'%(n,retail(n)) for n in sorted(cases)))
PY
set -- -ml -m4-single -std=gnu17 -O0 -ffunction-sections -fdata-sections -fno-strict-aliasing \
    -ffreestanding -DDOTR_DREAMCAST -Iinclude -Isrc -I"$out"
"$cc" "$@" -c src/sdk/dreamcast/numeric.c -o "$out/numeric.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c src/effect_lib/lk.c -o "$out/lk.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE -c dreamcast/tests/projection_numbers.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/test.o" "$out/lk.o" "$out/numeric.o" -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
  -ex 'break *main' -ex 'break *dotr_numbers_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
  -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' \
  -ex 'x/120xw &mismatch' >"$out/sim.log" 2>&1
n=$(wc -l < "$out/depth-cases.inc")
grep -Fx "cases=$((n+9)) failures=0" "$out/sim.log"
if [ -n "$mkdc" ]; then
    "$cc" "$@" -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE -DDOTR_NUMBERS_DISC -c dreamcast/tests/projection_numbers.c -o "$out/disc.o"
    kos-cc -Wl,--gc-sections "$out/disc.o" "$out/lk.o" "$out/numeric.o" -o "$out/guest.elf"
    "$mkdc" -N -n "DotRDC projection numbers" -e "$out/guest.elf" -o "$out/guest.cdi"
fi
