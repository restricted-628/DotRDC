#!/bin/sh
# Private USA startup-table probe, using the game queue and native /cd.
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original ELF}; iso=${2:?original ISO}; mkdc=${3:?mkdcdisc}
cc=${KOS_CC:?source the fork environment}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/sound-disc-XXXXXX)
echo "$out"
python3 -B - "$elf" "$iso" "$out" <<'PY'
import hashlib,sys
from pathlib import Path
sys.path.insert(0,"dreamcast")
from disc_map import Iso,emit
from effect_entries import read_tables
from screen_data import emit as screen
from resident_names import emit as aliases
elf,iso,out=map(Path,sys.argv[1:])
screen(elf,out/"screen.S")
aliases(Path.cwd(),out/"dotr_resident_aliases.generated.h")
alt=read_tables(elf.read_bytes())[1]
(out/"card.c").write_text("unsigned short AlternateCardIds[]={"+",".join(map(str,alt))+"};")
with iso.open("rb") as f:
    disc=Iso(f)
    emit(elf,out/"disc.c",disc)
    path="SOUND/BGM/PCMLIST.BIN"
    data=disc.read(*disc.find(path))
    if hashlib.sha256(data).hexdigest()!="8c2d4bcd06f5b74a6095bbf8632dcb7f5957ca936a42bd7d6a6c3c57565dd18a":
        raise ValueError("unexpected NTSC-U music table")
    dest=out/"files"/path
    dest.parent.mkdir(parents=True)
    dest.write_bytes(data)
    (out/"files"/"SHORT.BIN").write_bytes(bytes(range(79)))
    h=2166136261
    for b in data: h=((h^b)*16777619)&0xffffffff
    (out/"sound_oracle.h").write_text(f"#define TABLE_HASH {h}u\n")
PY
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
if [ -n "${DOTR_BGM_FAMILY_DIR:-}" ]; then
    case "${DOTR_TEST_BGM_ID:-2}" in
        2) family=F0002.ACX ;;
        2008) family=F0008.ACX ;;
        *) echo "supported playback fixtures: 2 and 2008" >&2; exit 2 ;;
    esac
    set -- "$@" -DDOTR_DC_ADX_BGM "-DDOTR_TEST_BGM_ID=${DOTR_TEST_BGM_ID:-2}"
    mkdir "$out/files/BGM"
    cp "$DOTR_BGM_FAMILY_DIR/$family" "$out/files/BGM/"
    python3 -B dreamcast/bgm_volumes.py "${DOTR_ACX_SOURCE:?}" "$out/files/BGM" "$out"
fi
"$cc" "$@" -Dmain=dotr_game_main -c src/core/main.c -o "$out/boot.o"
for source in "$out"/card.c "$out"/screen.S "$out"/disc.c src/sound/sd.c src/sound/sd_queue.c \
    src/sound/sdfs.c src/sound/sd_stream.c src/sound/szsound.c src/system/szfile.c src/system/szmem.c \
    src/duel/szduel_state.c src/render/rhmem.c src/sdk/dreamcast/file_strings.c \
    src/sdk/dreamcast/game_runtime.c dreamcast/tests/sound_disc.c; do
    "$cc" "$@" -c "$source" -o "$out/$(basename "$source").o"
done
kos-cc -O2 -std=gnu17 -ffunction-sections -Iinclude -c dreamcast/platform/kos_disc.c -o "$out/kos_disc.o"
set --
if [ -n "${DOTR_BGM_FAMILY_DIR:-}" ]; then
    kos-cc -O2 -std=gnu17 -ffunction-sections -Iinclude -I"$KOS_BASE/addons/libkosdec/libADX/include" \
        -I"$out" -I"${DOTR_ACX_SOURCE:?}/include" -c dreamcast/platform/kos_bgm.c -o "$out/kos_bgm.o"
    set -- "${DOTR_ADX_ARCHIVE:?}" "${DOTR_ACX_ARCHIVE:?}"
    if [ -n "${DOTR_BGM_SND_IFACE:-}" ]; then set -- "$DOTR_BGM_SND_IFACE" "$@"; fi
fi
kos-cc -Wl,--gc-sections "-Wl,-Map,$out/guest.map" "$out"/*.o "$@" -lm -o "$out/guest.elf"
"$mkdc" -N -n "DotRDC sound table" -D "$out/files" -e "$out/guest.elf" -o "$out/guest.cdi"
