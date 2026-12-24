#!/bin/sh
# Exercise the selected SDK work visitor or packed-row scheduler.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS Experimental}"
headers=${1:?practice headers directory}
archive=${2:?path to MONSTER.AFS}
pages=${3:-}
graphics=$KOS_BASE/kernel/arch/dreamcast/hardware/pvr
if test -d "$KOS_BASE/addons/libPVR/src"; then graphics=$KOS_BASE/addons/libPVR/src; fi
if test -d "$KOS_BASE/utils/host/chunk/include"; then
    chunk_headers=$KOS_BASE/utils/host/chunk/include
    deform_headers=$KOS_BASE/tests/pvr-deform-test/include
else
    chunk_headers=$KOS_BASE/utils/pvr-chunk-render-test/include
    deform_headers=$KOS_BASE/utils/pvr-deform-test/include
fi
set --
if test -f "$KOS_BASE/kernel/arch/dreamcast/include/dc/pvr_chunk_work.h"; then
    set -- -DDOTR_COMPACT_JOINT_SPANS "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_chunk_work.c"
fi
if grep -q '^#define DOTR_FIELD_LZ4 ' "$headers/practice_actor_plan.inc"; then
    set -- "$@" "$KOS_BASE/addons/libLZ4/upstream/lib/lz4.c"
fi
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/actor-work-XXXXXXXX)
case $(uname -s) in
    Darwin) gc=-Wl,-dead_strip ;;
    *) gc=-Wl,--gc-sections ;;
esac
if test "${DOTR_TEST_IDLE_BOUNDS:-0}" = 1; then
    (
        printf '%s\n' 'typedef float f32; typedef int s32; typedef short s16; typedef long long s64;'
        printf '%s\n' 'static int func_001A22C0(float x) {return (int)x;}'
        sed -n '/^f32 gRhMath_adwSinTable/,/^};/p; /^f32 RhMath_SinI(/,/^}/p; /^f32 RhMath_CosI(/,/^}/p' src/render/rhmath.c
        sed -n '/^void RhGeom_GetRotXYZMatrix(/,/^}/p; /^s64 RhGeom_RotationInterpolate(/,/^}/p' src/render/rhgeom.c
    ) | "${HOST_CC:-clang}" -O2 -Iinclude -ffp-contract=off -DDOTR_DREAMCAST -x c -c - -o "$out/rotation.o"
    sed -n '/^void dotr_model_root_normal_basis(/,/^}/p' src/sdk/dreamcast/vu0_vectors.c |
        "${HOST_CC:-clang}" -O2 -isystem "$KOS_BASE/addons/include" -DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD \
        -include sh4zam/shz_vector.h -x c -c - -o "$out/normal.o"
    set -- "$@" -DDOTR_TEST_IDLE_BOUNDS -DDOTR_DREAMCAST "$out/normal.o" "$out/rotation.o" \
        src/render/dotr_model_pose.c src/render/dotr_model_volume.c src/render/dotr_model_motion.c \
        dreamcast/math/model_draw_bounds.c
fi
"${HOST_CC:-clang}" -std=gnu17 -O2 -g -fsanitize=address,undefined \
    -ffp-contract=off -fno-strict-aliasing -ffunction-sections -fdata-sections "$gc" \
    -DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD \
    -Idreamcast/graphics -Idreamcast/math -Idreamcast/storage -Iinclude -I"$headers" \
    -I"$chunk_headers" -I"$deform_headers" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -isystem "$KOS_BASE/addons/include" dreamcast/tests/actor_work.c \
    dreamcast/graphics/practice_actor_binding.c dreamcast/graphics/retained_model_draw.c \
    dreamcast/math/model_vertex.c dreamcast/math/model_point.c \
    dreamcast/math/model_palette.c dreamcast/math/model_strip.c \
    "$graphics/pvr_chunk_model.c" "$graphics/pvr_chunk_render.c" "$graphics/pvr_chunk_cache.c" \
    "$@" -lm -o "$out/check"
"$out/check" "$archive" ${pages:+"$pages"}
