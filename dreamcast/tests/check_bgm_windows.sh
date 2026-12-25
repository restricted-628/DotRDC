#!/bin/sh
# From the game root with KOS_BASE pointing to the selected SDK.
set -eu
: "${KOS_BASE:?source the SDK environment first}" "${1:?compile directory}" "${2:?BGM directory}"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/music-windows"; rmdir "$tmp"' EXIT
lib=$KOS_BASE/addons/libkosdec
for profile in 1 2; do
  opt=
  if test "$profile" = 2; then opt=-DDOTR_BGM_LOOKAHEAD; fi
  "${HOSTCC:-cc}" -std=gnu17 -DMEDIA_ADX_MATH_HOST_TEST -O2 -fsanitize=address,undefined $opt -Iinclude/dreamcast \
    -I"$KOS_BASE/addons/libsh4zam/upstream/include" \
    -I"$1" \
    -I"$lib/libADX/include" \
    -I"$lib/libACX/include" dreamcast/tests/bgm_windows.c dreamcast/platform/adx_buffered_input.c "$lib/libACX/src/acx.c" \
    "$lib/libADX/src/decoder.c" \
    "$lib/libADX/src/adx_math.c" \
    "$lib/libADX/src/adx_setup.c" -lm -o "$tmp/music-windows"
  "$tmp/music-windows" "$2"
done
