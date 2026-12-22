#!/bin/sh
# Separate comparison build. Never modify the game's KOS pin or install
# an archive in the SDK. Source the game-pin KOS environment beforehand.
set -eu
fork=${1:?checkout containing accepted KOS correction}
out=${2:?fresh absolute private output directory}
pin=639e00c32f3ec285537759961baa18aae51e80ed
fix=1e8e82cd7cd880979949cc6ebb14a8c428f41631
test "$(git -C "$KOS_BASE" rev-parse HEAD)" = "$pin"
mkdir "$out"
git -C "$KOS_BASE" archive "$pin" kernel/arch/dreamcast/sound kernel/arch/dreamcast/include \
    utils/aica-firmware-check utils/aica-sequence-tool/native | tar -xf - -C "$out"
sound="$out/kernel/arch/dreamcast/sound"
"${KOS_MAKE:-make}" -s -C "$sound/arm" stream.drv
cmp "$sound/arm/stream.drv" "$KOS_BASE/kernel/arch/dreamcast/sound/arm/stream.drv"
git -C "$fork" diff "$fix^" "$fix" -- kernel/arch/dreamcast/sound/arm/main.c |
    patch -s -d "$out" -p1
test "$(git hash-object "$sound/arm/main.c")" = "$(git -C "$fork" rev-parse "$fix:kernel/arch/dreamcast/sound/arm/main.c")"
"${KOS_MAKE:-make}" -s -C "$sound/arm" stream.drv
# The layout checker resolves its inputs relative to its own script.
"${KOS_MAKE:-make}" -s -C "$sound/arm" KOS_BASE="$out" check-layout
"$KOS_BASE/utils/bin2c/bin2c" "$sound/arm/stream.drv" "$sound/snd_stream_drv.c" snd_stream_drv
kos-cc -O2 -I"$KOS_BASE/kernel/arch/dreamcast/include/dc/sound" -c "$sound/snd_iface.c" -o "$out/snd_iface.o"
