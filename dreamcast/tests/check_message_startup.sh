#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original ELF}; cc=$(command -v "${2:-sh-elf-gcc}"); mkdc=${3:-}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/message-startup-XXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_LEGACY_SCREEN_TEST -Iinclude -Isrc
for f in "$out/resident.S" src/system/szdebug.c src/game/szmsg.c src/system/sztext.c src/render/rhmem.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f").o"
done
"$cc" "$@" -c dreamcast/tests/message_startup.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/sim.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/sim.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_startup_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/sim.log" 2>&1
grep -Ex 'cases=[1-9][0-9]+ failures=0' "$out/sim.log"
if [ -n "$mkdc" ]; then
    "$cc" "$@" -DDOTR_STARTUP_DISC -c dreamcast/tests/message_startup.c -o "$out/disc.o"
    kos-cc -ffunction-sections -fdata-sections -Iinclude -c dreamcast/platform/kos_disc.c -o "$out/env.o"
    kos-cc -Wl,--gc-sections "$out/disc.o" "$out/env.o" "$out/resident.S.o" "$out/szdebug.c.o" \
        "$out/szmsg.c.o" "$out/sztext.c.o" "$out/rhmem.c.o" -o "$out/guest.elf"
    "$mkdc" -N -n "DotRDC message startup" -e "$out/guest.elf" -o "$out/guest.cdi"
fi
