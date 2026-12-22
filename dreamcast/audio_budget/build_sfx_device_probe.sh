#!/bin/sh
# Prepare a private cue/overlap/reselection guest. Does not run Flycast.
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:?supply sh-elf-gcc}")
sdk=${2:?supply pinned SDK checkout}
link=${3:?supply matched link-support directory containing kernel, SH4ZAM and startup}
banks=${4:?supply private authored SFB directory}
original=${5:?supply the original US ELF}
mkdc=$(command -v "${6:?supply mkdcdisc}")
export PATH="$(dirname "$cc"):$PATH"
out=${7:?supply a fresh absolute output directory outside the game worktree}
profile=${8:-default}
case "$profile" in
    default) reuse_flag= ;;
    flycast-reuse) reuse_flag=-DDOTR_DC_FLYCAST_BANK_REUSE ;;
    *) echo "unknown probe profile: $profile" >&2; exit 2 ;;
esac
test "$(git -C "$sdk" rev-parse HEAD)" = 0102277a228cbf7e6720285948dc6b199c5d97da
case "$out" in /*) ;; *) echo "the out directory must be absolute" >&2; exit 2 ;; esac
mkdir -p "$(dirname "$out")"
mkdir "$out"
mkdir -p "$out/files/SFX"
python3 -B - "$banks" "$original" "$out" "$link" <<'PY'
from pathlib import Path
import hashlib
import json
import os
import sys

banks, original, out, link = map(Path, sys.argv[1:])
data = original.read_bytes()
assert hashlib.sha1(data).hexdigest() == "bee9fc13d12ab2818822d905d820320fc6427f23"
sys.path.insert(0, "dreamcast")
from effect_entries import read_tables
alternate = read_tables(data)[1]
for member in (35, 505):
    assert member in alternate
(out / "cards.c").write_text("unsigned short AlternateCardIds[]={"
                            + ",".join(map(str, alternate)) + "};\n")
manifest = {row["bank"]: row["sha256"] for row in json.loads((banks/"manifest.json").read_text())}
for name in ("SYSTEM0", "M505", "M035"):
    source = banks / f"{name}.SFB"
    assert hashlib.sha256(source.read_bytes()).hexdigest() == manifest[name]
    os.link(source, out/"files"/"SFX"/source.name)
for name, expected in {
    "libkallisti.a": "10a4c8c8f471c4331d802a93071e0dd07348b8d21078253c8ef0c0637b063a04",
    "libsh4zam.a": "640dcbc864d953f18befc7f97ac4ca2f3b03fb95be1331d7df47144408a13674",
    "_kos_startup.o": "ec3a5f7757f9af742171bcc6ab56d5b0b7c77a86b034623fe66b963708a886fd",
}.items():
    assert hashlib.sha256((link/name).read_bytes()).hexdigest() == expected, name
PY
set -- -ml -m4-single -O2 -g -std=gnu17 -ffreestanding \
    -ffunction-sections -fdata-sections -fno-strict-aliasing \
    -D_arch_dreamcast=1 -D_arch_sub_pristine=1 -D__DREAMCAST__ -Iinclude -Isrc \
    -isystem "$sdk/include" -isystem "$sdk/kernel/arch/dreamcast/include"
for unit in src/sound/szsound.c src/sound/sd.c src/sound/sdrpc.c \
    src/sound/sd_queue.c src/sound/sd_stream.c src/render/rhmem.c \
    src/sdk/dreamcast/sound_work.c src/sdk/dreamcast/sfx_bank.c \
    src/sdk/dreamcast/sfx_read.c src/sdk/dreamcast/sfx_voice.c src/sdk/dreamcast/file_strings.c \
    src/duel/szduel_state.c dreamcast/platform/kos_sfx.c dreamcast/platform/kos_voice.c \
    dreamcast/platform/kos_disc.c dreamcast/audio_budget/sfx_device_probe.c "$out/cards.c"
do
    case "$unit" in
        src/sound/*) extra="-DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES" ;;
        src/sdk/*|src/duel/*|src/render/*) extra="-DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME" ;;
        *) extra= ;;
    esac
    "$cc" "$@" $extra $reuse_flag -c "$unit" -o "$out/$(basename "$unit" .c).o"
done
"$cc" -ml -m4-single -nostdlib -T"$sdk/utils/ldscripts/shlelf.xc" \
    -L"$link" -Wl,--gc-sections,-Map,"$out/guest.map" \
    -Wl,--defsym,_soundState_2=_soundState,--defsym,_soundOutRelated=_soundState+8 \
    -Wl,--defsym,_D_0034F6E8_2=_soundState+8 "$out"/*.o \
    -Wl,--start-group -lkallisti -lsh4zam -lm -lc -lgcc -Wl,--end-group -o "$out/guest.elf"
"$mkdc" -N -I -n "DotRDC SFX device probe" -D "$out/files" -e "$out/guest.elf" -o "$out/guest.cdi"
shasum -a 256 "$out/guest.elf" "$out/guest.cdi" "$out/files/SFX/"*.SFB
