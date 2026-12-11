#!/bin/sh
# Run from any directory with the selected KOS_BASE and SH toolchain in PATH.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/core-platform-XXXXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
set -- -ml -m4-single -Os -std=gnu17 -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -D_arch_dreamcast -D_arch_sub_pristine -D__DREAMCAST__ -Iinclude -Isrc -I"$out" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/include"
for unit in kos_disc kos_hsync; do
    "$cc" "$@" -c "dreamcast/platform/$unit.c" -o "$out/$unit.o"
done
for unit in src/core/main.c src/ai/talogic.c src/render/rhbase.c src/game/szgame.c src/system/szpad.c; do
    "$cc" "$@" -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c "$unit" -o "$out/$(basename "$unit" .c).o"
done
nm=${cc%gcc}nm
if "$nm" -u "$out/szpad.o" | grep -Ei 'scePad|padStates|controllerTwoBuffer|D_00325C'; then exit 1; fi
"$nm" -u "$out/talogic.o" | grep -q '_dotr_game_elapsed_us$'
if "$nm" -u "$out/talogic.o" | grep -q '_SzGame_GetHSyncCount$'; then exit 1; fi
if "$nm" -u "$out/main.o" | grep -Eq '(_func_0019B0F8|_D_002B8F[0-9A-F]{2}|_RhBase_Init|_SzGame_ClearGsMem|_dotr_set_scanout|_RhBase_GetBufferFormatEx)$'; then exit 1; fi
if "$nm" -u "$out/szgame.o" | grep -q '_RhText_BindAddress$'; then exit 1; fi
"$cc" "$@" -c dreamcast/graphics/duel_large_card_upload.c -o "$out/duel_large_card_upload.o"
for probe in core_platform native_field_wait core_texture_requests core_disc_wait disc_dma_route core_asset_reads prepared_texture_dma disc_wave_route maple_game_input; do
    "$cc" "$@" -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -c "dreamcast/tests/$probe.c" -o "$out/$probe.o"
    if test "$probe" = core_platform; then extra="$out/kos_disc.o $out/kos_hsync.o"; end=core_result
    elif test "$probe" = native_field_wait; then extra="$out/rhbase.o"; end=field_result
    elif test "$probe" = core_disc_wait; then extra=""; end=wait_result
    elif test "$probe" = core_asset_reads; then extra=""; end=asset_result
    elif test "$probe" = prepared_texture_dma; then extra="$out/duel_large_card_upload.o"; end=dma_result
    elif test "$probe" = disc_wave_route; then extra="$out/kos_disc.o"; end=wave_result
    elif test "$probe" = maple_game_input; then extra="$out/szpad.o"; end=pad_result
    elif test "$probe" = disc_dma_route; then extra="$out/kos_disc.o"; end=route_result
    else extra=""; end=texture_result; fi
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        "$out/$probe.o" $extra -lc -lgcc -o "$out/$probe.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$probe.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex "break *$end" -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/$probe.log" 2>&1
    grep -E '^checks=[1-9][0-9]* failures=0$' "$out/$probe.log"
done
