#!/bin/sh
# Source KOS Experimental's environ.sh first. Everything produced is private
# under ignored build/: the two files on this test CDI come from the user's ISO.
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original US executable}; disc=${2:?original cooked US ISO}
mkdc=${3:?mkdcdisc executable}; cc=${KOS_CC:?source the fork environment}
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/effect-disc-XXXXXX)
echo "$out"
python3 -B dreamcast/effect_entries.py "$elf" "$out/entries" c000 c572 b737
python3 -B dreamcast/effect_catalog.py "$out/entries/inventory.json" "$out/catalog.c"
python3 -B - "$elf" "$disc" "$out" <<'PY'
import hashlib,sys
from pathlib import Path
sys.path.insert(0,"dreamcast")
from disc_map import Iso,emit
from resident_names import emit as aliases
elf,disc,out=map(Path,sys.argv[1:])
aliases(Path.cwd(),out/"dotr_resident_aliases.generated.h")
with disc.open("rb") as f:
    iso=Iso(f)
    emit(elf,out/"disc_map.c",iso)
    for path in ("DATA/CMODULE.MRG","SOUND/CARD/SECTL.MRG"):
        dest=out/"files"/path
        dest.parent.mkdir(parents=True, exist_ok=True)
        data=iso.read(*iso.find(path))
        if path.startswith("DATA"):
            image=data[572*32768:572*32768+576]
            if hashlib.sha1(image).hexdigest()!="af222920a76dc7933db0f082e771ade6b4ff70a4":
                raise ValueError("C572 does not match inventory")
        dest.write_bytes(data)
    (out/"files"/"QUEUE.BIN").write_bytes(bytes((i*7+5)&255 for i in range(79)))
    def checksum(data):
        v=2166136261
        for b in data: v=((v^b)*16777619)&0xffffffff
        return v
    module=iso.find("DATA/CMODULE.MRG")[0]+572*16
    cue=iso.find("SOUND/CARD/SECTL.MRG")[0]+572
    (out/"disc_oracle.h").write_text(f"#define ORIGINAL_SECTOR {module}u\n"
        f"#define MODULE_CHECKSUM {checksum(iso.read(module,2048))}u\n"
        f"#define CUE_CHECKSUM {checksum(iso.read(cue,2048))}u\n")
PY
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME \
    -DDOTR_TEST_MANAGER -DDOTR_TEST_REAL_DISC -Iinclude -Isrc -I"$out"
for source in "$out"/entries/*.c; do
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE -c "$source" -o "$out/$(basename "$source" .c).o"
done
"$cc" "$@" -Dmain=dotr_game_main -c src/core/main.c -o "$out/boot.o"
for source in "$out/catalog.c" "$out/disc_map.c" src/battle/szeffect.c src/duel/szduel_ui.c \
    src/duel/szduel_state.c src/effect_lib/lk.c src/system/szfile.c src/system/szmem.c src/render/rhmem.c src/sdk/dreamcast/game_runtime.c \
    src/sdk/dreamcast/file_strings.c dreamcast/tests/effect_entry_camera.c dreamcast/tests/effect_manager_io.c \
    dreamcast/tests/disc_queue.c; do
    "$cc" "$@" -c "$source" -o "$out/$(basename "$source" .c).o"
done
kos-cc -O2 -std=gnu17 -ffunction-sections -Iinclude -c dreamcast/platform/kos_disc.c -o "$out/kos_disc.o"
kos-cc -Wl,--gc-sections,--wrap,SzDuel_GetPlayMotion "-Wl,-Map,$out/guest.map" "$out"/*.o -lm -o "$out/guest.elf"
"$mkdc" -N -n "DotRDC effect disc test" -D "$out/files" -e "$out/guest.elf" -o "$out/guest.cdi"
