#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?retail NTSC-U executable}
cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/campaign-mode-XXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/resident.o"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -fkeep-static-functions -fdiagnostics-color=never -Werror=return-local-addr -Werror=overflow \
    -DDOTR_DREAMCAST -Iinclude -Isrc -ffunction-sections -fdata-sections
"$cc" "$@" -DDOTR_DREAMCAST_GAME -DDOTR_DC_LEGACY_SCREEN_TEST -c src/campaign/tkcamp.c -o "$out/tkcamp.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c src/battle/szeffect.c -o "$out/effect.o"
"$cc" "$@" -c src/sdk/dreamcast/game_runtime.c -o "$out/runtime.o"
"$cc" "$@" -DDOTR_DREAMCAST_GAME -c dreamcast/tests/campaign_mode.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=SzEffect_LoadModule,--wrap=SzEffect_SetIntensityOnly \
    "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *campaign_mode_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first_bad=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures, *(unsigned int*)&first_bad' >"$out/run.log" 2>&1
grep -Fx 'checks=308 failures=0 first_bad=0' "$out/run.log"
