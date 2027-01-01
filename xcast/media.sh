#!/bin/bash
set -eo pipefail
adapter="$(cd "$(dirname "$0")/adx" && pwd)"
sdk="${KOS_BASE:?Use Xcast to select KOS-Experimental}"
target="$sdk/../TargetLibraries/KOSdec"
port="${1:?Specify build directory}"
src="$sdk/addons/libKOSdec"
mkdir -p "$port/stage/include/kosdec" "$port/stage/lib/dreamcast" "$port/link-support/dreamcast"
cp -R "$src/libADX" "$port/libADX"
cd "$port/libADX"
patch -s -p4 < "$adapter/game.patch"
cp "$adapter/adx_borrowed_producer.h" include/kosdec/
cp "$adapter/"{snd_aica_linear_volume.h,aica-linear-levels.inc} src/
gmake -sj3 ADX_ORDINARY_STEREO=1 ADX_ORDINARY_TL=1 ADX_FLYCAST_ORDINARY_RESTART=1 \
 SHZ_INCLUDE="$sdk/addons/libsh4zam/upstream/include" BUILD=.build/dotr sh4
cp .build/dotr/sh4/libADX.a "$port/stage/lib/dreamcast/"
cp include/kosdec/*.h "$port/stage/include/kosdec/"
for name in libACX libSFD;do
 cp "$src/$name/include/kosdec/"*.h "$port/stage/include/kosdec/"
 cp "$target/$name/sh4/$name.a" "$port/stage/lib/dreamcast/"
done
for name in libkallisti libsh4zam libPVR; do
 dir="$sdk/addons/lib/dreamcast"
 if [[ "$name" == libkallisti ]]; then dir="$sdk/lib/dreamcast";fi
 ln -s "$dir/$name.a" "$port/link-support/dreamcast/$name.a"
done
