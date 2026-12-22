#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original ELF}; disc=${2:?original ISO}; mkdc=${3:?mkdcdisc}; cc=${KOS_CC:?source fork environment}
mkdir -p build/dreamcast
guest=${4:-battle_stage}
case $guest in battle_stage|model_texanim) ;; *) exit 2;; esac
out=$(mktemp -d "build/dreamcast/${guest}_XXXXXX"); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B dreamcast/screen_data.py "$elf" "$out/screen.S"
python3 -B - "$elf" "$disc" "$out" "$guest" <<'PY'
import sys,struct
from pathlib import Path
sys.path.insert(0,"dreamcast")
from disc_map import Iso,emit
from resident_names import emit as aliases
from effect_entries import image_reader
elf,disc,out=map(Path,sys.argv[1:4])
aliases(Path.cwd(),out/"dotr_resident_aliases.generated.h")
span=image_reader(elf.read_bytes())
with (out/"ids.S").open("x") as f:
    print(".data\n.balign 2\n.global _AlternateCardIds\n_AlternateCardIds:",file=f)
    ids=span(0x2cd8a0,854*2)
    for i in range(0,len(ids),16): print(".byte "+",".join(map(str,ids[i:i+16])),file=f)
with disc.open("rb") as f:
    iso=Iso(f)
    emit(elf,out/"disc_map.c",iso)
    if sys.argv[4]=='model_texanim':
        # Real first RH2 member; the loose-file script is a controlled input,
        # not claimed to ship as text on disc.
        start,total=iso.find('DATA/TEXANM.MRG')
        hdr=iso.read(start,0x60)
        size=struct.unpack_from('<I',hdr,8)[0]
        assert hdr[:4]==b'RH2\0' and size==0x10770 and size<=total
        files=out/"files"; files.mkdir()
        (files/"first.tm2").write_bytes(iso.read(start,size))
        (files/"first.anm").write_bytes(b'LOOP:*:X:3:1:8x9:1,2:14,13')
        # Packed RH0 models already carry native-layout animation entries;
        # exercise both retail records without converting invented text.
        merged=iso.read(*iso.find("DATA/MODEL.MRG"))
        word=lambda addr: struct.unpack("<I",span(addr,4))[0]
        group=word(0x292a50+34*4); offsets=word(0x292e80+34*4)
        for ix in (2,3):
            pos=group+word(offsets+4*ix); end=group+word(offsets+4*(ix+1))
            model=merged[pos:end]
            assert model[:4]==b'RH0\0'
            tbl=struct.unpack_from("<I",model,0x38)[0]
            tex,_,anim,_=struct.unpack_from("<4I",model,tbl+16)
            assert model[tex:tex+4]==b'RH2\0' and model[anim:anim+24]==bytes.fromhex(
                '07ff14000100051040008000000000000000000000000000')
            (files/f"pack{ix}.rh0").write_bytes(model)
        sys.exit(0)
    name="DATA/STAGECAM.MRG"
    data=iso.read(*iso.find(name))
    p=out/"files"/name
    p.parent.mkdir(parents=True);p.write_bytes(data)
# Original sector intervals; independent of the generated linker objects.
ends=(0,1,3,5,6,7,8,9,10,11,12)
assert len(data)==ends[-1]*2048
rows=[]
for a,b in zip(ends,ends[1:]):
    chunk=data[a*2048:b*2048]; h=2166136261
    for x in chunk: h=((h^x)*16777619)&0xffffffff
    rows.append(f"{{{len(chunk)},0x{h:08x}u}}")
(out/"battle_oracle.h").write_text("static const unsigned expected[10][2]={"+",".join(rows)+"};\n")
PY
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
"$cc" "$@" -Dmain=dotr_game_main -c src/core/main.c -o "$out/boot.o"
"$cc" -ml -m4-single -std=gnu17 -O0 -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -Iinclude -Isrc \
    -c src/sdk/dreamcast/numeric.c -o "$out/numeric.o"
for src in "$out/resident.S" "$out/screen.S" "$out/ids.S" "$out/disc_map.c" src/battle/szbattle.c \
    src/battle/szeffect.c src/battle/szmodel.c src/game/szview.c src/render/rhgeom.c \
    src/render/rhmem.c src/render/rhmath.c src/render/rhtext.c src/system/szfile.c src/system/szmem.c \
    src/duel/szduel_state.c src/duel/szduel_ui.c src/sdk/dreamcast/game_runtime.c \
    src/sdk/dreamcast/file_strings.c "dreamcast/tests/$guest.c"; do
    extra=
    if [ "$src" = src/battle/szmodel.c ]; then extra=-DDOTR_TEST_MODEL_REFERENCE; fi
    "$cc" "$@" $extra -c "$src" -o "$out/$(basename "$src").o"
done
kos-cc -O2 -std=gnu17 -ffunction-sections -Iinclude -c dreamcast/platform/kos_disc.c -o "$out/kos_disc.o"
kos-cc -Wl,--gc-sections "-Wl,-Map,$out/guest.map" "$out"/*.o -lm -o "$out/guest.elf"
"$mkdc" -N -n "DotRDC $guest" -D "$out/files" -e "$out/guest.elf" -o "$out/guest.cdi"
