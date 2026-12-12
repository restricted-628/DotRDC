#!/bin/sh
# KOS_BASE must supply Compact vertex work and its initialized SH4ZAM headers.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
headers=${1:?practice headers directory}
archive=${2:?path to MONSTER.AFS}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/actor-work-XXXXXXXX)
case $(uname -s) in
    Darwin) gc=-Wl,-dead_strip ;;
    *) gc=-Wl,--gc-sections ;;
esac
"${HOST_CC:-clang}" -std=gnu17 -O2 -g -fsanitize=address,undefined \
    -ffp-contract=off -fno-strict-aliasing -ffunction-sections -fdata-sections "$gc" \
    -DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD -DDOTR_COMPACT_JOINT_SPANS \
    -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -Iinclude -I"$headers" \
    -I"$KOS_BASE/utils/pvr-deform-test/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -isystem "$KOS_BASE/addons/include" dreamcast/tests/actor_work.c \
    dreamcast/graphics/practice_actor_binding.c dreamcast/graphics/retained_model_draw.c \
    dreamcast/math/model_vertex.c dreamcast/math/model_point.c \
    dreamcast/math/model_palette.c dreamcast/math/model_strip.c \
    "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_chunk_work.c" -lm -o "$out/check"
"$out/check" "$archive"
