#!/bin/bash
set -eo pipefail
sdk="${KOS_BASE:?Select the Xcast SDK first}"
movie="$sdk/addons/libKOSdec/libSFD"
math="$sdk/addons/libsh4zam/upstream"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -O2 -std=gnu17 -DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD -isystem "$math/include" \
  -idirafter "$sdk/addons/include" -I"$movie/src" -I"$movie/include" -I"$movie/../libADX/include" \
  xcast/check_sfd.c "$movie/src/"{decoder,demux,idct}.c "$math/source/sw/shz_xmtrx_sw.c" \
  -lm -pthread -o "$tmp/check"
"$tmp/check"
