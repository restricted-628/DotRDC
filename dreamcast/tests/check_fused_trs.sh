#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p build/dreamcast
: "${KOS_BASE:?source the matching SDK first}"
out=$(mktemp -d build/dreamcast/fused-trs-XXXXXXXX)
cc=${HOST_CC:-clang}
shz="$KOS_BASE/addons/libsh4zam/upstream"
set -- -std=gnu17 -O2 -ffp-contract=off -fno-strict-aliasing -fsanitize=address,undefined \
    -DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD -DDOTR_DREAMCAST -Iinclude -isystem "$shz/include"

# Compile only these game routines: common.h requires a 32-bit target.
(
    printf '%s\n' 'typedef float f32; typedef int s32; typedef short s16; float dotr_geom_current[16];'
    printf '%s\n' '#include <stddef.h>'
    sed -n '/^f32 gRhMath_adwSinTable/,/^};/p; /^f32 RhMath_SinI(/,/^}/p; /^f32 RhMath_CosI(/,/^}/p' src/render/rhmath.c
    sed -n '/^void RhGeom_UnitMatrix(/,/^}/p; /^void RhGeom_GetRotXYZMatrix(/,/^}/p' src/render/rhgeom.c
    printf '%s\n' 'typedef struct {'
    sed -n '/^    f32 rotation\[12\];/,/^void RhGeom_GetScaleRotXYZTransMatrix(/p; /^void RhGeom_GetScaleRotXYZTransMatrix(/,/^}/ { /^void RhGeom_GetScaleRotXYZTransMatrix(/!p; }' src/render/rhgeom.c
) | "$cc" "$@" -x c -c - -o "$out/game.o"
sed -n '/^void dotr_model_root_normal_basis(/,/^}/p' src/sdk/dreamcast/vu0_vectors.c |
    "$cc" "$@" -include sh4zam/shz_vector.h -x c -c - -o "$out/normal.o"
"$cc" "$@" -Ddotr_model_to_view=reference_view -c src/render/dotr_model_placement.c -o "$out/ref.o"
"$cc" "$@" -DDOTR_DC_FUSED_TRS src/render/dotr_model_placement.c dreamcast/tests/fused_trs.c \
    "$shz/source/sw/shz_xmtrx_sw.c" "$shz/source/sw/shz_matrix_sw.c" \
    "$out/game.o" "$out/ref.o" "$out/normal.o" -lm -o "$out/test"
"$out/test"
