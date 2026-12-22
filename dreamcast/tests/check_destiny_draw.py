"""Run the game rule on SH-4 and compare its records with the NTSC-U ELF."""
import itertools
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/"dreamcast"))
from effect_entries import image_reader

def check(build, elf, cc):
    span=image_reader(elf.read_bytes())
    out=Path(tempfile.mkdtemp(prefix="destiny-",dir=build.parent))
    print(out,flush=True)
    src=build/"src"
    objs=[src/p for p in ("rules/ta_effects_3.o","duel/szduel_state.o",
                          "duel/szduel_board.o","duel/szduel_unit.o","battle/szmodel.o",
                          "duel/szduel_cards.o","sdk/dreamcast/game_runtime.o","sdk/dreamcast/numeric.o",
                          "rules/ta_util.o","render/ex3d.o","duel/szduel_act.o",
                          "system/szdata.o","game/szgame.o","game/szview.o",
                          "render/rhgeom.o","render/rhmath.o","render/rhmem.o")]
    subprocess.run([cc,"-ml","-m4-single","-std=gnu17","-O0","-ffreestanding",
                    "-DDOTR_DREAMCAST","-DDOTR_DREAMCAST_GAME","-I"+str(root/"include"),
                    root/"dreamcast/tests/destiny_draw.c",build/"resident_data.o",build/"screen_data.o",*objs,
                    "-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections","-lc","-lgcc","-o","test.elf"],
                   cwd=out,check=True)
    cmds=["set endian little","target sim","load","break *main","break *destiny_done",
          "run","set $r15=0xf0000","continue","dump binary memory draw.bin &seen (char*)&seen+31680",
          "dump binary memory hand.bin &hands (char*)&hands+432"]
    with (out/"sim.log").open("w") as log:
        subprocess.run([str(cc).removesuffix("gcc")+"gdb","-nx","-q","-batch","test.elf",
                        *itertools.chain.from_iterable(("-ex",c) for c in cmds)],
                       cwd=out,stdout=log,stderr=subprocess.STDOUT,check=True)
    if " in destiny_done ()" not in (out/"sim.log").read_text():
        raise RuntimeError(f"SH-4 sim did not reach end of hand deals: {out/'sim.log'}")

    # Independent kind-weight oracle: read each actual EE switch target,
    # interpret its immediate assignments and halfword stores, including
    # the unconditional branch's delay-slot store.
    weights=[]
    for pc, in struct.iter_unpack("<I",span(0x30fcb0,21*4)):
        regs={0:0}; offsets={}
        for ins, in struct.iter_unpack("<I",span(pc,7*4)):
            op,rs,rt=ins>>26,(ins>>21)&31,(ins>>16)&31
            imm=struct.unpack("<h",struct.pack("<H",ins&65535))[0]
            if op==9 and rs==0: regs[rt]=imm
            elif op==0x29 and rs==18: offsets[imm]=regs[rt]
            elif ins>>16!=0x1000: raise ValueError(f"unrecognized kind case at {pc:x}: {ins:08x}")
            if len(offsets)==3: break
        weights.append(tuple(offsets[i] for i in (0,2,4)))
    records=list(struct.iter_unpack("<4H4h5i2B2x",(out/"draw.bin").read_bytes()))
    cases=itertools.product(range(9),range(22),range(2),range(2))
    for (row,kind,mode,repeat),actual in zip(cases,records,strict=True):
        side=(row+kind+mode)&1
        flag=row | mode<<4
        cards=(999,)*3; w=(-777,)*3; evt=(555,)*4; rc=-1
        if kind<len(weights):
            w=weights[kind]
            flag|=128
            if not repeat:
                rc=1
                cards=struct.unpack("<3H",span(0x2b8700+row*6,6))
                a=w[0]+80*mode; b=w[1]+40*mode
                w=(10+a,20+b,70-a-b)
                if not mode: evt=(0x72,1-side,0,0)
        expect=(*cards,0xa55a,*w,-777,*evt,rc,flag,0x83)
        assert actual==expect,(row,kind,mode,repeat,actual,expect)
    print(f"PASS: {len(records)} real destiny calls, all 21 supported leader kinds and invalid kind")
    hand=list(struct.iter_unpack("<9i",(out/"hand.bin").read_bytes()))
    for i,seed in enumerate((61,90,41,70,61,70)):
        rnd=lambda n:(n*0x5851f42d4c957f2d+1) & ((1<<64)-1)
        sample=lambda n:(n>>32)&0x7fffffff
        first=rnd(seed)
        roll=sample(first)*100//(1<<31)
        if i<4: assert roll==(9,10,29,30)[i]
        row=1 if i<4 else (8 if i==4 else 0)
        deck=[17,18]
        for j in range(2):
            uses_draw=j==0 and row!=0
            card=struct.unpack("<3H",span(0x2b8700+row*6,6))[int(roll>=10)+int(roll>=30)] if uses_draw else 999
            if card==999: card=deck.pop(0)
            expect=(1,2,3,4,card,len(deck),row|128 if row else 0,sample(rnd(first) if uses_draw else first),5)
            assert hand[2*i+j]==expect,(i,j,hand[2*i+j],expect)
    print("PASS: 12 real hand deals including threshold equality, one-use state, deck fallback and RNG advancement")

if __name__=="__main__":
    check(*(Path(a).resolve() for a in sys.argv[1:]))
