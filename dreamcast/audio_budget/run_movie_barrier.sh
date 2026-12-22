#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:?supply sh-elf-gcc}")
sdk=${2:?supply the SDK checkout}
mode=${3:-barrier}
reuse_flags=
case "$mode" in
    barrier)
        sound_flags="-DDOTR_DC_ADX_BGM -DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES"
        test_flags=
        expected="films=2 banks=1 ports=1 starts=3 stops=2"
        ;;
    sfx-only)
        sound_flags="-DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES"
        test_flags=-DDOTR_TEST_SFX_ONLY
        expected="films=2 banks=1 ports=1 starts=3 stops=2"
        ;;
    bank-reselect)
        sound_flags="-DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES"
        test_flags=-DDOTR_TEST_BANK_RESELECT
        expected="films=0 banks=1 ports=1 starts=3 stops=3"
        ;;
    bank-reuse)
        sound_flags="-DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES"
        reuse_flags=-DDOTR_DC_FLYCAST_BANK_REUSE
        test_flags="$reuse_flags -DDOTR_TEST_BANK_REUSE"
        expected="films=0 banks=1 ports=1 starts=3 stops=3"
        ;;
    *) echo "unknown mode: $mode" >&2; exit 2 ;;
esac
case "$(git -C "$sdk" rev-parse HEAD)" in
    0102277a228cbf7e6720285948dc6b199c5d97da|2c9cf53c3cf6616b4155c01498d86c8f67df4514|\
    cf125de989e6d491e41a38efe512d8ffc87aeef4|0c9b47bf442dbbac0be4e9b3a88b3c67514644a3|\
    49b428cd3d51ea6246eeafabcb218f10bcdde3d5) ;;
    *) echo "unqualified sound interface revision" >&2; exit 2 ;;
esac
out=$(mktemp -d "${TMPDIR:-/tmp}/dotr-movie-barrier.XXXXXX")
echo "evidence: $out"
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -g -ffreestanding \
    -ffunction-sections -fdata-sections -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_WIDE_SOUND_STREAM -Iinclude -Isrc \
    -D_arch_dreamcast=1 -isystem "$sdk/include" -isystem "$sdk/kernel/arch/dreamcast/include"
for unit in src/sound/szsound.c src/sound/sd.c src/sound/sdrpc.c \
    src/sound/sd_queue.c src/sound/sd_stream.c src/render/rhmem.c \
    src/game/szgame.c src/sdk/dreamcast/sound_work.c src/sdk/dreamcast/sfx_bank.c \
    src/sdk/dreamcast/sfx_voice.c dreamcast/platform/kos_sfx.c dreamcast/platform/kos_voice.c \
    dreamcast/audio_budget/movie_barrier.c
do
    case "$unit" in
        src/sound/*|src/sdk/dreamcast/sound_work.c) extra_flags=$sound_flags ;;
        dreamcast/audio_budget/*) extra_flags="$test_flags $sound_flags" ;;
        dreamcast/platform/kos_sfx.c|dreamcast/platform/kos_voice.c) extra_flags=$reuse_flags ;;
        *) extra_flags= ;;
    esac
    "$cc" "$@" $extra_flags -c "$unit" -o "$out/$(basename "$unit" .c).o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--defsym,_soundState_2=_soundState,--defsym,_soundOutRelated=_soundState+8 \
    -Wl,--defsym,_D_0034F6E8_2=_soundState+8 "$out"/*.o -lm -lc -lgcc -o "$out/barrier.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/barrier.elf" -ex 'set endian little' \
    -ex 'target sim' -ex load -ex 'break *main' -ex 'break *movie_barrier_result' \
    -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "checks=%u failures=%u films=%u banks=%u ports=%u starts=%u stops=%u\n", checks, failures, films, uploads, reserved, starts, stop_posts' \
    >"$out/run.log" 2>&1
cat "$out/run.log"
grep -Eq "^checks=[1-9][0-9]* failures=0 $expected\$" "$out/run.log"
if [ "$mode" = sfx-only ] && "${cc%gcc}nm" "$out/barrier.elf" | grep -q '_dotr_bgm_'; then
    echo "SFX-only link retains a BGM backend symbol" >&2
    exit 1
fi
