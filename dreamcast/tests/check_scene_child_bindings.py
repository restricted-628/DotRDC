"""Verify the original private callee, scene argument, array base and iteration
stride for each native DOTR_SCENE_CHILD site. Takes the NTSC-U MWO directory.
This checks call addresses, not whether the recovered effect renders correctly.
"""
from pathlib import Path
import csv,hashlib,re,struct,sys
assets=Path(sys.argv[1]);root=Path(__file__).resolve().parents[2];out=[]
reg={r['name']:r for r in csv.DictReader(open(root/'config/modules.tsv'),delimiter='\t')}
defn=re.compile(r'^(?:static )?(?:void|s32|u32|s16|f32|int)\s+(func_([0-9A-F]{8})_\w+)\(([^;{}]*)\) \{$')
call=re.compile(r'^\s*DOTR_SCENE_CHILD\((func_[0-9A-F]{8}_\w+), g, (\w+), ([ijk]), (0x[0-9a-f]+), (0x[0-9a-f]+)\);$')
def move(x):
 if x>>26==28 and x&0x7ff==0x628 and ((x>>16)&31)==0:
  return ((x>>11)&31,(x>>21)&31)
 if x>>26==0 and (x&63) in (0x21,0x25,0x2d) and ((x>>16)&31)==0:
  return ((x>>11)&31,(x>>21)&31)
def preserves(x,regs):
 op=x>>26
 if move(x):return move(x)[0] not in regs
 if op in (2,3,4,5,6,7,0x14,0x15,0x16,0x17,0x28,0x29,0x2b,0x31,0x39,0x3f):return True
 if op in (9,10,11,12,13,14,15,0x20,0x21,0x23,0x24,0x25,0x37):return (x>>16&31) not in regs
 if op==0 and (x&63) in (0,2,3,4,6,7,9,0x21,0x23,0x24,0x25,0x26,0x2a,0x2b,0x2d):return (x>>11&31) not in regs
 return False
def layout(w,j,start,end):
 # Require the two argument instructions immediately before JAL and in
 # its delay slot. Other compiler schedules remain unclassified.
 pair=[w[j-1],w[j+1]]
 s=[move(x) for x in pair if move(x) and move(x)[0]==4]
 a=[x for x in pair if x>>26==9 and (x>>16)&31==5]
 if len(s)!=1 or len(a)!=1:return
 scene=s[0][1];it=a[0]>>21&31;offset=a[0]&65535
 if not (16<=scene<=23 and 16<=it<=23) or scene==it or not(0<offset<0x8000):return
 for k in range(j+2,min(end-1,j+350)):
  br=w[k];delay=w[k+1];disp=(br&65535)-65536
  if br>>26!=5 or not br&0x8000 or (br>>16)&31:continue
  head=k+1+disp
  if not max(start+3,j-350)<=head<=j-2:continue
  if delay>>26!=9 or delay>>21&31!=it or delay>>16&31!=it or not(0<delay&65535<0x8000):continue
  if not any(move(x)==(it,scene) for x in w[head-3:head]):continue
  # The iterator and scene live in callee-saved registers. Accept only
  # instructions with known GPR effects throughout the dispatch loop.
  if not all(preserves(x,(it,scene)) for x in w[head:k+1]):continue
  return offset,delay&65535
for p in sorted((root/'src/mod').glob('*.c')):
 defs={};calls=[];here=None
 for line in p.read_text().splitlines():
  m=defn.match(line)
  if m:here=int(m[2],16);defs[m[1]]=(here,m[3])
  elif line=='}':here=None
  elif 'DOTR_SCENE_CHILD(' in line:
   m=call.match(line)
   assert m and here,(p,line)
   calls.append((here,*m.groups()))
 if not calls:continue
 r=reg[p.stem];base=int(r['entry'],0)+128
 d=(assets/(p.stem+'.mwo')).read_bytes();assert hashlib.sha1(d).hexdigest()==r['sha1']
 w=struct.unpack_from('<%dI'%(int(r['text'],0)//4),d,128)
 for caller,name,arr,idx,offset,stride in calls:
  assert name in defs,(p,name)
  target,args=defs[name];params=args.split(',')
  assert len(params)==2 and all('*' in x for x in params),(p,name)
  end=min([a for a,_ in defs.values() if a>caller]+[base+len(w)*4])
  sites=[i for i in range((caller-base)//4,(end-base)//4) if w[i]==(0x0c000000|target>>2)]
  assert len(sites)==1,(p,name,sites)
  j=sites[0];l=layout(w,j,(caller-base)//4,(end-base)//4)
  assert l==(int(offset,0),int(stride,0)),(p,name,l,offset,stride)
  out.append((p.stem,name,arr,idx,*l,base+j*4))
assert out
print(f'Verified child call targets and element geometry at {len(out)} sites in {len(set(r[0] for r in out))} overlays.')
