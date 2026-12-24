#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original ELF}; cc=$(command -v "${2:-sh-elf-gcc}"); mkdc=${3:-}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/camera-startup-XXXXXX); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B dreamcast/screen_data.py "$elf" "$out/screen.S"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -Iinclude -Isrc
headers=${SH4ZAM_HEADERS:-${KOS_BASE:+$KOS_BASE/addons/libsh4zam/upstream/include}}
test -f "$headers/sh4zam/shz_vector.h" || { echo "Set SH4ZAM_HEADERS or KOS_BASE" >&2; exit 2; }
set -- "$@" -Wa,--isa=sh4 -isystem "$headers" -ffp-contract=off
"$cc" "$@" -DDOTR_DC_SHZ_GEOMETRY -DNDEBUG -c src/sdk/dreamcast/vu0_vectors.c -o "$out/vectors.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c src/game/szfade.c -o "$out/native-fade.o"
"${cc%gcc}nm" "$out/native-fade.o" >"$out/fade-symbols"
grep -q ' U _dotr_native_fade$' "$out/fade-symbols"
if grep -E 'SzFade_Draw_Pipe|ExSortPrim|RhBase_.*Vif' "$out/fade-symbols"; then exit 1; fi
objs="$out/vectors.o"
for f in "$out/resident.S" "$out/screen.S" src/game/szview.c src/game/szview_look.c src/duel/szduel_cards.c src/game/szfade.c src/render/rhgeom.c \
    src/render/rhmem.c src/render/rhmath.c src/render/exprim.c src/render/rhbase.c src/sdk/dreamcast/numeric.c; do
    case $f in
        src/sdk/dreamcast/numeric.c) game="-DDOTR_DC_SHZ_TRIG -DNDEBUG" ;;
        src/render/rhgeom.c|src/render/rhmath.c) game="-DDOTR_DREAMCAST_GAME -DDOTR_DC_SHZ_GEOMETRY" ;;
        *) game=-DDOTR_DREAMCAST_GAME ;;
    esac
    if [ "$f" = src/game/szfade.c ]; then game="$game -DDOTR_TEST_FADE_REFERENCE"; fi
    o="$out/$(basename "$f").o"; "$cc" "$@" $game -c "$f" -o "$o"; objs="$objs $o"
done
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c dreamcast/tests/camera_startup.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/test.o" $objs -lm -lc -lgcc -o "$out/sim.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/sim.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *camera_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u first=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures, *(unsigned int*)&first_line' >"$out/sim.log" 2>&1
tail -1 "$out/sim.log"
grep -Eqx 'cases=[1-9][0-9]* failures=0 first=0' "$out/sim.log"
if [ -n "$mkdc" ]; then
    "$cc" "$@" -DDOTR_DREAMCAST_GAME -DDOTR_CAMERA_DISC -c dreamcast/tests/camera_startup.c -o "$out/disc.o"
    "$cc" "$@" -DDOTR_DREAMCAST_GAME -c src/system/szmem.c -o "$out/heap.o"
    kos-cc -Wl,--gc-sections "$out/disc.o" "$out/heap.o" $objs -o "$out/guest.elf"
    "$mkdc" -N -n "DotRDC camera startup" -e "$out/guest.elf" -o "$out/guest.cdi"
fi
