#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
sdk=${3:-}
headers=${4:-} # Optional generated panel/guide/banner includes from the selected game build.
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/builddeck-XXXXXX); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
# Independently read original ELF section bytes, not generated resident data or
# the production comparators. Equal cards are identical IDs; no assumed sort stability.
python3 -B - "$elf" "$out/deck_oracle.h" <<'PY'
import struct,sys
from pathlib import Path
elf=Path(sys.argv[1]).read_bytes()
off,=struct.unpack_from('<I',elf,32)
stride,n=struct.unpack_from('<HH',elf,46)
sections=[struct.unpack_from('<10I',elf,off+i*stride) for i in range(n)]
def span(at,size):
    for _,kind,_,va,src,length,*_ in sections:
        if kind==1 and va<=at<=va+length-size:
            return elf[src+at-va:src+at-va+size]
    raise ValueError(hex(at))
deck=[4+37*(i%20) for i in range(40)]
bag=set(deck)|{853,42,77,96,501}
newest={deck[-1],42,77,96,501}
cards=span(0x2bf080,20*854)
def cls(i): return cards[20*i]
def init(i): return (i not in newest,cls(i),i)
def ap(i): return (-(struct.unpack_from('<H',cards,20*i+8)[0]&8191),i)
def array(xs): return '{'+','.join(map(str,xs))+'}'
lines=[f'enum {{ fixture_cost = {sum(cards[20*i+3] for i in deck)} }};']
lines.append("u16 AlternateCardIds[] = "+array(struct.unpack('<854H',span(0x2cd8a0,1708)))+";")
for name,values in [('initial_bag',sorted(bag,key=init)),('initial_deck',sorted(deck,key=init)),
                    ('class_bag',sorted(bag,key=lambda i:(cls(i),i))),('ap_deck',sorted(deck,key=ap))]:
    lines.append(f'static const u16 {name}[] = {array(values)};')
for label,values in [('name_bag',bag),('name_deck',deck),('rebuilt',(bag-{77})|{311})]:
    orders=[]
    for address in (0x2ccb48,0x2cd1f4):
        names=struct.unpack('<854H',span(address,1708))
        assert sorted(names)==list(range(854))
        orders.append(array(sorted(values,key=lambda i:(names[i],i))))
    lines.append(f'static const u16 {label}[2][{len(values)}] = {{'+','.join(orders)+'};')
Path(sys.argv[2]).write_text('\n'.join(lines)+'\n')
PY
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -fkeep-static-functions -fdiagnostics-color=never -Werror=return-local-addr -Werror=overflow \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -I"$out" -Iinclude -Isrc
for f in "$out/resident.S" src/battle/szeffect.c src/duel/szduel_builddeck.c src/duel/szduel_board.c \
    src/duel/szduel_customduel.c src/duel/szduel_act.c src/duel/szduel_map.c src/duel/szduel_cards.c \
    src/duel/szduel_unit.c src/rules/ta_enchant.c \
    src/duel/szduel_state.c src/duel/szduel_trade.c src/system/szdata.c src/system/szpad.c src/render/rhmem.c src/sdk/dreamcast/game_runtime.c; do
    case $f in
        src/sdk/*) game="";;
        src/duel/szduel_customduel.c|src/duel/szduel_builddeck.c) game="-DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_DECK_EDIT";;
        *) game=-DDOTR_DREAMCAST_GAME;;
    esac
    "$cc" "$@" $game -c "$f" -o "$out/$(basename "$f").o"
done
expected=8442
peak='echo '
if test -n "$sdk"; then
    panel=
    if test -n "$headers"; then
        python3 -B - "$elf" "$headers" "$out" <<'PY'
import hashlib, sys
from pathlib import Path
sys.path.insert(0, 'dreamcast/graphics/tools')
from cook_duel_banner_font import cook, image_reader, label_glyphs
elf=Path(sys.argv[1]).read_bytes()
source=Path(sys.argv[2])/'duel_banner_font.inc'
actual=source.read_bytes()
if (hashlib.sha256(actual).hexdigest()!='6efa78a3c5a2e8d7ef23172c13f9f68c12515d5e9d53417523a1ad38ccbe428a'
        or actual!=cook(elf)[2].encode()):
    raise SystemExit('Wrong card-name recipes')
read=image_reader(elf)
from cook_duel_guide import cook as cook_guide
dest=Path(sys.argv[3])
cook_guide(read,dest)
sys.path.insert(0,'dreamcast/effects')
from practice_profile import lesson_header
lesson_header(Path.cwd(), dest, Path(sys.argv[1]))
if hashlib.sha256((dest/'duel_guide_layout.inc').read_bytes()).hexdigest()!='86ba2af0aa871de1a2366b7eea443d5d419ff3741bd9c18ea34701feaa7cfa9b':
    raise SystemExit('Wrong Maple guide layout')
with (Path(sys.argv[3])/'name_oracle.h').open('w') as out:
    print('static const unsigned short names[854][2] = {',file=out)
    for i in range(854):
        line=label_glyphs(read,320+i)
        print('{%d,%d},'%(len(line),sum(w for _,w in line)),file=out)
    print('};',file=out)
PY
        set -- "$@" -DDECK_CONTENT_CHECK -I"$out" -I"$headers"
        panel="dreamcast/graphics/duel_player_panel_draw.c dreamcast/graphics/practice_lesson.c"
        panel="$panel dreamcast/graphics/gallery_bank.c dreamcast/graphics/duel_window_assets.c"
        panel="$panel dreamcast/tests/gallery_ghosts.c dreamcast/graphics/picture_draw.c"
        panel="$panel dreamcast/graphics/gallery_texture.c"
        peak='printf "largest catalog row=%u bytes; composed sample=%u bytes; map layer=%u bytes; custom=%u bytes error=%u\n", *(unsigned int*)&deck_peak, *(unsigned int*)&deck_bank_bytes, *(unsigned int*)&map_peak, *(unsigned int*)&custom_peak, *(unsigned int*)&custom_error'
    fi
    for f in dreamcast/graphics/deck_draw.c dreamcast/graphics/duel_window_icon.c \
        $panel dreamcast/tests/deck_draw.c "$sdk/kernel/arch/dreamcast/hardware/pvr/pvr_prim.c"; do
        "$cc" "$@" -Os -ffp-contract=off -fno-keep-static-functions -D_arch_dreamcast \
            -Idreamcast/graphics -Idreamcast/storage -Idreamcast/math -I"$sdk/include" \
            -I"$sdk/addons/include" -I"$sdk/kernel/arch/dreamcast/include" \
            -isystem "$sdk/addons/libsh4zam/upstream/include" \
            -c "$f" -o "$out/$(basename "$(dirname "$f")")-$(basename "$f").o"
    done
    set -- "$@" -DDECK_DRAW_CHECK
    expected=8514
    if test -n "$headers"; then expected=20512; fi
fi
"$cc" "$@" -DDOTR_DREAMCAST_GAME -I"$out" -c dreamcast/tests/builddeck.c -o "$out/guest.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=SzSound_SetOutput,--wrap=dotr_picture_read \
    "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *builddeck_result' -ex run -ex 'set $r15=0x300000' -ex continue \
    -ex "$peak" -ex 'printf "cases=%u failures=%u first_bad=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures, *(unsigned int*)&first_bad' >"$out/run.log" 2>&1
grep -Fx "cases=$expected failures=0 first_bad=0" "$out/run.log"
