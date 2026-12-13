#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
disc=${3:-}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/campaign-ui-XXXXXX); echo "$out"
python3 -B - "$elf" "$out/ui_refs.h" <<'PY'
from pathlib import Path
import sys,struct
sys.path.insert(0,'dreamcast')
from effect_entries import image_reader
read=image_reader(Path(sys.argv[1]).read_bytes())
# Ordinary sprite, single-texel-width slice, and large picture; reversed UV,
# exactly 256, and greater-than-256 width quad. Read the original EE records
# for the independent oracle, without embedding asset bytes in the test.
indices=[7,17,149,39,176,148]
def row(xs): return '{'+','.join(map(str,xs))+'}'
uv=[row(struct.unpack('<9h',read(0x2950a0+20*n,18))) for n in indices]
Path(sys.argv[2]).write_text('static const u16 indices[]='+row(indices)+';\nstatic const s16 atlas[][9]={'+','.join(uv)+'};\n')
PY
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -fkeep-static-functions -fdiagnostics-color=never -Werror=return-local-addr -Werror=overflow \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_LEGACY_SCREEN_TEST -Iinclude -Isrc -I"$out"
for name in resident screen; do
    python3 -B "dreamcast/${name}_data.py" "$elf" "$out/$name.S"
    "$cc" -ml -m4-single -c "$out/$name.S" -o "$out/$name.o"
done
for f in src/campaign/taku_ui.c src/campaign/taku_camp_cinema.c src/campaign/tkmc.c src/render/exprim.c src/render/rhbase.c src/battle/szeffect.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f" .c).o"
done
"$cc" "$@" -c dreamcast/tests/campaign_ui.c -o "$out/check.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_campaign_ui_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "cases=%u failures=%u first_line=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures, *(unsigned int*)&first_line' >"$out/run.log" 2>&1
grep -Fx 'cases=678 failures=0 first_line=0' "$out/run.log"
if [ -n "$disc" ]; then
    "$cc" "$@" -DDOTR_CAMPAIGN_UI_DISC -c dreamcast/tests/campaign_ui.c -o "$out/disc.o"
    kos-cc -Wl,--gc-sections "$out/disc.o" "$out/resident.o" "$out/screen.o" "$out/taku_ui.o" \
        "$out/taku_camp_cinema.o" "$out/tkmc.o" "$out/exprim.o" "$out/rhbase.o" "$out/szeffect.o" -o "$out/guest.elf"
    "$disc" -N -n "DotRDC campaign UI" -e "$out/guest.elf" -o "$out/guest.cdi"
fi
