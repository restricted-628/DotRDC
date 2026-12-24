#!/bin/sh
# Usage: sh dreamcast/tests/run_effect_helper.sh CASE /path/to/sh-elf-gcc
set -eu
cd "$(dirname "$0")/../.."
test_flags=
impl_flags=
case "${1:-}" in
  duel-ai) exec sh dreamcast/tests/check_duel_ai.sh "${2:-sh-elf-gcc}" ;;
  transit) impl=src/effect_lib/lk.c; test=effect_transit; stop=dotr_transit_result; cases=48 ;;
  local-color-b039|local-color-b135|local-color-b221|local-color-b395|local-color-b556|local-color-b644|local-color-b648)
    module=${1#local-color-}
    impl=; test_flags="-DDOTR_MODULE_SOURCE=\"mod/$module.c\" -DDOTR_LOCAL_COLOR=${module}_01E00080"
    test=module_local_color; stop=dotr_local_color_result; cases=4 ;;
  quad-color) impl=src/effect_lib/objlib.c; test=effect_quad_color; stop=dotr_quad_color_result; cases=320 ;;
  card-rgba) impl='src/battle/szeffect.c src/duel/szduel_ui.c src/duel/szduel_board.c'; test=card_rgba; stop=dotr_color_result; cases=8 ;;
  display-request) impl=src/core/main.c; impl_flags=-Dmain=dotr_game_main; test=display_request; stop=dotr_display_result; cases=5 ;;
  effect-rotation) impl=src/effect_lib/objlib.c; test=effect_rotation; stop=dotr_rotation_result; cases=64 ;;
  practice-board) impl=src/tutorial/tatuto.c; test=practice_board; stop=dotr_practice_result; cases=153 ;;
  blackout) impl=src/effect_lib/shfx.c; test=effect_blackout; stop=dotr_blackout_result; cases=1024 ;;
  byte-steps) impl=src/effect_lib/lk.c; test=effect_byte_steps; stop=dotr_byte_steps_result; cases=3042 ;;
  rgb) impl=src/effect_lib/objlib.c; test=effect_rgb; stop=dotr_rgb_result; cases=2048 ;;
  ring) impl='src/effect_lib/objlib.c src/render/ex3d.c'; test_flags=-DEx3d_RotTransPersAuto=dotr_test_project; test=c051_ring; stop=dotr_ring_result; cases=2 ;;
  packet-math) impl='src/effect_lib/objlib.c src/sdk/dreamcast/numeric.c'; test=packet_math; stop=dotr_packet_result; cases=77 ;;
  sound-queue) impl=src/sound/sd_queue.c; test=sound_queue; stop=dotr_queue_result; cases=12 ;;
  sound-controls) impl='src/sound/szsound.c src/sound/sd.c src/sound/sd_stream.c'; impl_flags='-DDOTR_DC_ADX_BGM -DDOTR_DC_SFX_VOICES'; test=sound_controls; stop=dotr_control_result; cases=7 ;;
  sound-native-work) impl='src/sound/szsound.c src/sound/sd.c src/sound/sdrpc.c src/sound/sd_queue.c src/sound/sd_stream.c src/render/rhmem.c'; impl_flags='-DDOTR_DC_ADX_BGM -DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES'; test_flags=$impl_flags; test=sound_native_work; stop=dotr_native_result; cases=29 ;;
  sound-cue) impl='src/sound/szsound.c src/sound/sd.c src/sound/sd_stream.c'; test=sound_cue; stop=dotr_cue_result; cases=14 ;;
  sound-start) impl='src/sound/szsound.c src/sound/sd.c src/sound/sdrpc.c src/sound/sd_queue.c src/render/rhmem.c src/sdk/dreamcast/file_strings.c'; test=sound_start; stop=dotr_sound_result; cases=15 ;;
  geometry) impl=src/effect_lib/g.c; test=effect_geometry; stop=dotr_geometry_result; cases=16 ;;
  camera) impl='src/render/rhgeom.c src/render/rhview.c src/render/rhmem.c src/render/rhmath.c src/render/ex3d.c src/sdk/dreamcast/numeric.c'; test=native_camera; stop=dotr_camera_result; cases=9 ;;
  lights) impl='src/render/rhgeom.c src/render/rhgeomex.c src/render/rhmath.c src/sdk/dreamcast/numeric.c'; test=native_lights; stop=dotr_lights_result; cases=6 ;;
  textures) impl='src/system/sztext.c src/render/rhmem.c'; test=native_textures; stop=dotr_textures_result; cases=10 ;;
  facing) impl='src/effect_lib/g.c src/effect_lib/shfx.c src/render/rhgeom.c src/render/rhmath.c src/sdk/dreamcast/numeric.c'; test=effect_facing; stop=dotr_facing_result; cases=32 ;;
  material) impl='src/effect_lib/objlib.c src/effect_lib/shfx.c src/render/exprim.c'; test=effect_material; stop=dotr_material_result; cases=9 ;;
  scene) impl='src/effect_lib/objlib.c src/render/ex3d.c'; test_flags=-DEx3d_RotTransPersAuto=dotr_test_project; test=c051_scene; stop=dotr_scene_result; cases=72 ;;
  scene-projection) impl='src/effect_lib/objlib.c src/render/ex3d.c src/render/rhgeom.c src/render/rhview.c src/render/rhmem.c src/render/rhmath.c src/sdk/dreamcast/numeric.c'; test_flags=-DDOTR_C051_REAL_GEOMETRY; test=c051_scene; stop=dotr_scene_result; cases=72 ;;
  scene-packets) impl='src/effect_lib/objlib.c src/render/ex3d.c src/render/rhgeom.c src/render/rhview.c src/render/rhmem.c src/render/rhmath.c src/render/exprim.c src/system/sztext.c src/sdk/dreamcast/numeric.c'; test_flags='-DDOTR_C051_REAL_GEOMETRY -DDOTR_C051_REAL_PACKETS'; test=c051_scene; stop=dotr_scene_result; cases=72 ;;
  sine-table) impl='src/effect_lib/objlib.c src/sdk/dreamcast/numeric.c'; test=effect_sine_table; stop=dotr_sine_result; cases=32 ;;
  *) echo "unknown SH-4 fixture: ${1:-<missing>}" >&2; exit 2 ;;
esac
cc=$(command -v "${2:-sh-elf-gcc}")
gdb=${cc%gcc}gdb
mkdir -p build/dreamcast
out=$(mktemp -d "build/dreamcast/$1-XXXXXX")
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0, "dreamcast"); from resident_names import emit; emit(Path.cwd(), Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
if [ "$test" = sound_start ] || [ "$test" = sound_cue ] || [ "$test" = sound_controls ] || [ "$test" = sound_native_work ]; then
    elf=${DOTR_ORIGINAL_ELF:?supply original US executable}
    python3 -B dreamcast/screen_data.py "$elf" "$out/data.S"
    python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from disc_map import emit; emit(sys.argv[1],sys.argv[2])' "$elf" "$out/disc.c"
    impl="$impl $out/data.S $out/disc.c"
fi
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
objects=
case "$test:$test_flags" in
  effect_facing:*|native_camera:*|native_lights:*|c051_scene:*DOTR_C051_REAL_GEOMETRY*)
    sh4zam_headers=${SH4ZAM_HEADERS:-${KOS_BASE:+$KOS_BASE/addons/libsh4zam/upstream/include}}
    if [ ! -f "$sh4zam_headers/sh4zam/shz_vector.h" ]; then
        printf '%s\n' 'Set SH4ZAM_HEADERS to the pinned SH4ZAM include root.' >&2
        exit 2
    fi
    "$cc" "$@" -DNDEBUG -isystem "$sh4zam_headers" -c src/sdk/dreamcast/vu0_vectors.c -o "$out/vu0_vectors.o"
    objects="$out/vu0_vectors.o"
    ;;
esac
for unit in $impl; do
    "$cc" "$@" $impl_flags -fno-strict-aliasing -c "$unit" -o "$out/impl-$(basename "$unit" .c).o"
    objects="$objects $out/impl-$(basename "$unit" .c).o"
done
"$cc" "$@" $test_flags -DDOTR_DREAMCAST_MODULE -I"$out" -c "dreamcast/tests/$test.c" -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out/test.o" $objects -lm -lc -lgcc -o "$out/steps.elf"
# Freestanding guest: install the simulator stack before main's prologue.
"$gdb" -nx -q -batch "$out/steps.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex "break *$stop" -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx "cases=$cases failures=0" "$out/run.log"
