#!/bin/sh
# Exercise the selected SDK work visitor or packed-row scheduler.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
headers=${1:?practice headers directory}
archive=${2:?path to MONSTER.AFS}
pages=${3:-}
set --
if test -f "$KOS_BASE/kernel/arch/dreamcast/include/dc/pvr_chunk_work.h"; then
    set -- -DDOTR_COMPACT_JOINT_SPANS "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_chunk_work.c"
fi
if grep -q '^#define DOTR_FIELD_LZ4 ' "$headers/practice_actor_plan.inc"; then
    set -- "$@" "$KOS_BASE/addons/liblz4/upstream/lib/lz4.c"
fi
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/actor-work-XXXXXXXX)
case $(uname -s) in
    Darwin) gc=-Wl,-dead_strip ;;
    *) gc=-Wl,--gc-sections ;;
esac
"${HOST_CC:-clang}" -std=gnu17 -O2 -g -fsanitize=address,undefined \
    -ffp-contract=off -fno-strict-aliasing -ffunction-sections -fdata-sections "$gc" \
    -DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD \
    -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -Iinclude -I"$headers" \
    -I"$KOS_BASE/utils/pvr-chunk-cache-test/include" -I"$KOS_BASE/utils/pvr-chunk-render-test/include" \
    -I"$KOS_BASE/utils/pvr-deform-test/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -isystem "$KOS_BASE/addons/include" dreamcast/tests/actor_work.c \
    dreamcast/graphics/practice_actor_binding.c dreamcast/graphics/retained_model_draw.c \
    dreamcast/math/model_vertex.c dreamcast/math/model_point.c \
    dreamcast/math/model_palette.c dreamcast/math/model_strip.c \
    "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_chunk_model.c" \
    "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_chunk_render.c" \
    "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_chunk_cache.c" \
    "$@" -lm -o "$out/check"
"$out/check" "$archive" ${pages:+"$pages"}
