#!/bin/sh
# Source the pinned KOS environment first. The inputs come from sfx_author.py.
set -eu
cd "$(dirname "$0")/../.."
banks=${1:?cooked bank directory}; mkdc=${2:?mkdcdisc}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/sfx-disc-XXXXXX)
echo "$out"
mkdir -p "$out/files/SFX"
for b in SYSTEM0 CARD00 M013 M035 M505; do cp "$banks/$b.SFB" "$out/files/SFX/"; done
kos-cc -std=gnu17 -O2 -ffunction-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc \
    -c src/sound/sdrpc.c -o "$out/sdrpc.o"
kos-cc -std=gnu17 -O2 -Iinclude src/sdk/dreamcast/sfx_bank.c src/sdk/dreamcast/sfx_read.c \
    dreamcast/platform/kos_disc.c dreamcast/tests/sfx_banks.c "$out/sdrpc.o" -Wl,--gc-sections -o "$out/guest.elf"
"$mkdc" -N -n "DotRDC SFX Banks" -D "$out/files" -e "$out/guest.elf" -o "$out/guest.cdi"
