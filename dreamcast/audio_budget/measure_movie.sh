#!/bin/sh
# Link only reachable workspace-sizing functions from the pinned, read-only SDK.
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:?supply sh-elf-gcc}")
sdk=${2:?supply the SDK checkout}
shz=${3:-$sdk/addons/libsh4zam/upstream}
test "$(git -C "$sdk" rev-parse HEAD)" = 0102277a228cbf7e6720285948dc6b199c5d97da
test "$(git -C "$shz" rev-parse HEAD)" = 4fb8aa074384826069528b5c767720c008f88c80
out=$(mktemp -d "${TMPDIR:-/tmp}/dotr-movie-budget.XXXXXX")
echo "evidence: $out"
sfd="$sdk/addons/libkosdec/libSFD"
set -- -ml -m4-single -std=gnu17 -O0 -g -ffreestanding -ffunction-sections -fdata-sections \
    -I"$sfd/include" -I"$sdk/addons/libkosdec/libADX/include" -I"$sdk/addons/libkosdec/libADX/src" -I"$shz/include" \
    -I"$sdk/include" -I"$sdk/kernel/arch/dreamcast/sound" -I"$sdk/kernel/arch/dreamcast/include" -D_arch_dreamcast=1
for unit in "$sfd"/src/playback_workspace.c "$sfd"/src/title_workspace.c \
    "$sfd"/src/audio.c "$sfd"/src/audio_stream.c "$sfd"/src/decoder.c \
    "$sfd"/src/player.c "$sfd"/src/present.c "$sfd"/src/playback.c \
    dreamcast/audio_budget/movie_workspace.c
do
    object="$out/$(basename "$unit" .c).o"
    "$cc" "$@" -c "$unit" -o "$object"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out"/*.o -lm -lc -lgcc -o "$out/size.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/size.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *workspace_result' \
    -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "measured=%d movie_workspace_bytes=%u alignment=%u decoder_external_bytes=%u\n", measured, workspace.bytes, workspace.alignment, workspace.decoder_bytes' \
    >"$out/run.log" 2>&1
cat "$out/run.log"
grep -Eq '^measured=1 movie_workspace_bytes=[1-9][0-9]* alignment=[1-9][0-9]* decoder_external_bytes=0$' "$out/run.log"
