#!/bin/sh
# Source KOS Experimental environ.sh first; retain every generated CDI.
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original US executable}; mkdc=${2:?mkdcdisc}; profile=${3:-screen}
case "$profile" in screen) guest=screen_start;; present) guest=present_game;; *) exit 2;; esac
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/"$profile"-start-XXXXXX)
echo "$out"
python3 -B dreamcast/screen_data.py "$elf" "$out/screen.S"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_TEST_BOOT_REFERENCE -Iinclude -Isrc
"$KOS_CC" "$@" -c "$out/screen.S" -o "$out/screen.o"
set -- "$@" -include common.h -include ps2/platform.h
"$KOS_CC" "$@" -c src/sdk/dreamcast/game_packets.c -o "$out/packets.o"
"$KOS_CC" "$@" -c src/sdk/libdev.c -o "$out/libdev.o"
"$KOS_CC" "$@" -DDOTR_DREAMCAST_GAME -Dmain=dotr_game_main -c src/core/main.c -o "$out/boot.o"
for src in src/render/rhbase.c src/game/szgame.c "dreamcast/tests/$guest.c"; do
    "$KOS_CC" "$@" -DDOTR_DREAMCAST_GAME -c "$src" -o "$out/$(basename "$src" .c).o"
done
kos-cc -O2 -DDOTR_TEST_BOOT_REFERENCE -Iinclude -c dreamcast/platform/kos_hsync.c -o "$out/timer.o"
if [ "$profile" = present ]; then
    for src in src/system/szfile.c src/system/sztext.c src/system/szpad.c src/system/rhmemcard.c src/render/rhgeom.c src/render/rhview.c src/render/rhmath.c src/render/rhmem.c src/sdk/dreamcast/game_runtime.c; do
        "$KOS_CC" "$@" -DDOTR_DREAMCAST_GAME -c "$src" -o "$out/$(basename "$src" .c).o"
    done
    for src in dreamcast/platform/kos_display.c dreamcast/platform/kos_boot_services.c dreamcast/platform/kos_disc.c dreamcast/platform/kos_pad.c dreamcast/tests/pad_source.c dreamcast/tests/present_pixels.c; do
        kos-cc -O2 -DDOTR_TEST_BOOT_REFERENCE -ffunction-sections -fdata-sections -Iinclude -c "$src" -o "$out/$(basename "$src" .c).o"
    done
    kos-cc -O2 -Iinclude -Ddotr_pad_sample=pad_fixture_sample -Dmaple_enum_dev=pad_fixture_enum -Dcont_get_snapshot=pad_fixture_snapshot -c dreamcast/platform/kos_pad.c -o "$out/scripted-pad.o"
fi
kos-cc -Wl,--gc-sections -Wl,--wrap=dotr_pad_sample "-Wl,-Map,$out/guest.map" "$out"/*.o -lLZ4 -o "$out/guest.elf"
"$mkdc" -N -n "DotRDC screen startup" -e "$out/guest.elf" -o "$out/guest.cdi"
