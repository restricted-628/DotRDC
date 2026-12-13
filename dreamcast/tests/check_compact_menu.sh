#!/bin/sh
# Use objects from the asset-backed compile_c.py --sections build.
set -eu
cd "$(dirname "$0")/../.."
base=${1:?game object directory}; cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/compact-menu-XXXXXX)
echo "$out"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing -DDOTR_DREAMCAST \
    -ffunction-sections -fdata-sections -Iinclude -Isrc
"$cc" "$@" -c dreamcast/tests/compact_save_menu.c -o "$out/test.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c src/campaign/tkmc.c -o "$out/tkmc.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c src/campaign/taku_camp_act.c -o "$out/taku_camp_act.o"
"${cc%gcc}nm" -u "$out/tkmc.o" "$out/taku_camp_act.o" >"$out/imports"
if grep -E 'sceMc|func_00194(248|380)|arch_dcache_wback_all_indexed' "$out/imports"; then exit 1; fi
"$cc" "$@" -c src/sdk/dreamcast/save.c -o "$out/save.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/test.o" "$base/resident_data.o" "$out/tkmc.o" \
    "$out/taku_camp_act.o" "$out/save.o" \
    "$base/src/sdk/dreamcast/game_runtime.o" "$base/src/system/szdata.o" \
    "$base/src/render/rhmem.o" "$base/src/battle/szeffect.o" -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_compact_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "cases=%u failures=%u fresh_payload=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures, *(unsigned int*)&fresh_payload' >"$out/sim.log" 2>&1
grep -E '^cases=[1-9][0-9]* failures=0 fresh_payload=13$' "$out/sim.log"
