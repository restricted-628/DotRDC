"""Check private scene-step call bindings and whether incoming EE a1 is used.
Run with the original NTSC-U assets/modules directory. Unknown opcodes,
calls, branches outside a function or non-unique bindings do not pass.
The result concerns ABI/dataflow, not the effect's visual correctness.
"""
from pathlib import Path
import collections
import csv
import hashlib
import re
import struct
import sys
root=Path(__file__).resolve().parents[2]
assets=Path(sys.argv[1])
reg={r['name']:r for r in csv.DictReader(open(root/'config/modules.tsv'),delimiter='\t')}
def word_io(x):
 # Only the EE instruction subset needed by the prefix walks. An unknown
 # instruction is not assumed to preserve a register.
 op=x>>26;rs=x>>21&31;rt=x>>16&31;rd=x>>11&31;fn=x&63
 if op in (8,9,10,11,12,13,14,24,25,0x1e,0x20,0x21,0x23,0x24,0x25,0x27,0x37):return ((rs,),rt)
 if op==15:return ((),rt)
 if op in (0x1f,0x28,0x29,0x2b,0x3f):return ((rs,rt),0)
 if op in (0x31,0x39):return ((rs,),0)
 if op==0x11 and rs==4:return ((rt,),0)
 if op==0x11 and rs==0:return ((),rt)
 if op==0x11 and rs>=16:return ((),0)
 if op==0 and fn in (0,2,3,0x38,0x3a,0x3b,0x3c,0x3e,0x3f):return ((rt,),rd)
 if op==0 and fn in (26,27):return ((rs,rt),0)
 if op==0 and fn in (16,18):return ((),rd)
 if op==0 and fn in (4,6,7,0x21,0x23,0x24,0x25,0x26,0x27,0x2a,0x2b,0x2d,0x2f):return ((rs,rt),rd)
 if op==28 and x&0x7ff==0x628:return ((rs,rt),rd)
 return None
# Calls below are special only where the exact resident code proves it:
# two three-instruction leaf getters preserve a1; the two other prologues
# kill it before any instruction can consume it.
image=(assets.parent/'SLUS_205.15').read_bytes()
assert hashlib.sha1(image).hexdigest()=='bee9fc13d12ab2818822d905d820320fc6427f23'
phoff=struct.unpack_from('<I',image,28)[0]
entsize,num=struct.unpack_from('<HH',image,42)
def resident_words(addr,count):
 for i in range(num):
  kind,offset,vaddr,_,size=struct.unpack_from('<5I',image,phoff+i*entsize)
  if kind==1 and vaddr<=addr and addr+4*count<=vaddr+size:
   return struct.unpack_from('<%dI'%count,image,offset+addr-vaddr)
 raise ValueError(hex(addr))
for addr,last in [(0x1f53a0,0x8c22be9c),(0x1f5380,0x8c22be98)]:
 assert resident_words(addr,3)==(0x3c010032,0x03e00008,last)
for addr,length in [(0x19a5c8,4),(0x1a22c0,3)]:
 for n,x in enumerate(resident_words(addr,length)):
  reads,writes=word_io(x)
  assert 5 not in reads and (writes==5)==(n==length-1)

def zero_arg_at_call(words,at):
 # The delay slot executes last. Stop at the closest write or any
 # unmodelled instruction, rather than accepting a stale zero.
 for i in [at+1,at-1,at-2,at-3]:
  x=words[i]
  io=word_io(x)
  if io is None:return False
  if io[1]==5:return x in (0x70002e28,0x24050000)
 return False

def dead(w,start,end,base,defs,depth=0):
 # Explore with incoming a1 still live. A write without reading it kills
 # this path. Conditional branches enqueue both successors, and a likely
 # branch skips its delay slot on the not-taken path.
 pending=[start];visited=set()
 def step(x):
  io=word_io(x)
  if io is None:return 'unknown '+hex(x)
  if 5 in io[0]:return 'read '+hex(x)
  return 'dead' if io[1]==5 else 'live'
 while pending:
  i=pending.pop()
  if i in visited:continue
  if i<start or i>=end:return 'leaves body'
  visited.add(i)
  x=w[i];op=x>>26
  if op in (4,5,6,7,20,21,22,23,2,3) or (op==1 and ((x>>16)&31) in (0,1)) or (x>>16 in (0x4500,0x4501)) or x==0x03e00008:
   if op==1 and ((x>>21)&31)==5:return 'branch uses a1'
   if op in (4,5,6,7,20,21,22,23) and 5 in ((x>>21)&31,(x>>16)&31):return 'branch uses a1'
   delay=step(w[i+1])
   branch=(op in (4,5,6,7,20,21,22,23))
   if branch and (op>=20):pending.append(i+2)
   if delay=='dead':continue
   if delay!='live':return delay
   if x==0x03e00008:continue
   if op==3:
    target=(x&0x3ffffff)*4
    if target in (0x19a5c8,0x1a22c0):continue  # verified prologues kill incoming a1
    if target not in (0x1f53a0,0x1f5380):
     bounds=[a for a,_ in defs.values()]
     if depth or target not in bounds:return 'call '+hex(target)
     last=min([a for a in bounds if a>target]+[base+len(w)*4])
     sub=dead(w,(target-base)//4,(last-base)//4,base,defs,depth+1)
     if sub!='dead':return sub
    pending.append(i+2) # conservatively assume a proven callee might preserve a1
   elif op==2:pending.append(((x&0x3ffffff)*4-base)//4)
   else:
    rel=(x&65535)-65536 if x&32768 else x&65535
    pending.append(i+1+rel)
    if op not in (20,21,22,23) and not (op==4 and ((x>>21)&31)==((x>>16)&31)):pending.append(i+2)
  else:
   result=step(x)
   if result=='live':pending.append(i+1)
   elif result!='dead':return result
 return 'dead'
definition=re.compile(r'^(?:static )?(?:void|s32|u32|s16|f32|int)\s+(func_([0-9A-F]{8})_\w+)\(([^;{}]*)\) \{$')
site=re.compile(r'^\s*DOTR_SCENE_STEP\((func_[0-9A-F]{8}_\w+), g\);$')
cnt=collections.Counter()
for p in sorted((root/'src/mod').glob('*.c')):
 src=p.read_text(); defs={};calls=[];enclosing=None
 for line in src.splitlines():
  m=definition.match(line)
  if m:
   enclosing=int(m[2],16);defs[m[1]]=(enclosing,m[3])
  elif line=='}':enclosing=None
  elif (m:=site.match(line)):calls.append((enclosing,m[1]))
 if not calls:continue
 row=reg[p.stem];d=(assets/(p.stem+'.mwo')).read_bytes()
 assert hashlib.sha1(d).hexdigest()==row['sha1'];base=int(row['entry'],0)+128
 w=struct.unpack_from('<%dI'%(int(row['text'],0)//4),d,128)
 for caller,n in calls:
  assert caller is not None and n in defs and '*' in defs[n][1] and ',' not in defs[n][1],(p,n)
  addr=defs[n][0]
  end=min([a for a,_ in defs.values() if caller is not None and a>caller]+[base+len(w)*4])
  at=[j for j in range((caller-base)//4,(end-base)//4) if w[j]==(0x0c000000|addr>>2)] if caller else []
  if len(at)!=1:cnt['no unique JAL']+=1;continue
  j=at[0]
  if not zero_arg_at_call(w,j):cnt['no zero']+=1;continue
  aend=min([a for a,_ in defs.values() if a>addr]+[base+len(w)*4]);verdict=dead(w,(addr-base)//4,(aend-base)//4,base,defs);cnt[verdict]+=1
assert cnt=={'dead':156},cnt
print('Verified 156 scene calls: bound private target, zero in a1, no live use of incoming a1.')
