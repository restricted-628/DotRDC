#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/radial-cell-XXXXXX)
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -ffp-contract=off -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
"$cc" "$@" -c src/effect_lib/lk.c -o "$out/lk.o"
for n in 513 613 grid emitter spot; do
    case "$n" in
        spot) src=overlay_spot; flag=; stop=dotr_spot_result ;;
        grid) src=overlay_draw_work; flag=-DDOTR_C603_NATIVE; stop=dotr_draw_work_result ;;
        emitter) src=overlay_particles; flag=; stop=dotr_particle_result ;;
        *) src=radial_cell; flag=-DDOTR_C${n}_NATIVE; stop=dotr_radial_result ;;
    esac
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE ${flag:+"$flag"} -I"$out" -c "dreamcast/tests/$src.c" -o "$out/check.o"
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/check.o" "$out/lk.o" -lc -lgcc -o "$out/check.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
        -ex load -ex 'break *main' -ex "break *$stop" -ex run \
        -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "checks=%u errors=%u\n", *(unsigned int*)&checks, *(unsigned int*)&errors' >"$out/$n.log" 2>&1
    grep -E '^checks=[1-9][0-9]* errors=0$' "$out/$n.log"
done
