#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?retail NTSC-U executable}
cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/campaign-map-XXXXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/resident.o"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -ffunction-sections -fdata-sections
for mode in native legacy; do
    if [ "$mode" = legacy ]; then set -- "$@" -DDOTR_DC_LEGACY_SCREEN_TEST; fi
    "$cc" "$@" -c src/campaign/taku_camp.c -o "$out/$mode.o"
    "${cc%gcc}objcopy" --weaken-symbol=_Taku_Camp_3D_LeaderModel "$out/$mode.o" "$out/$mode-probe.o"
    "$cc" "$@" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        dreamcast/tests/campaign_map.c "$out/$mode-probe.o" "$out/resident.o" -lc -lgcc -o "$out/$mode.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$mode.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex 'break *map_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
        -ex 'printf "checks=%u failures=%u digest=%u\n", *(unsigned*)&checks, *(unsigned*)&failures, *(unsigned*)&digest' >"$out/$mode.log" 2>&1
    grep -E '^checks=[1-9][0-9]* failures=0 digest=' "$out/$mode.log"
done
test "$(sed -n 's/^checks=.* digest=//p' "$out/native.log")" = "$(sed -n 's/^checks=.* digest=//p' "$out/legacy.log")"
