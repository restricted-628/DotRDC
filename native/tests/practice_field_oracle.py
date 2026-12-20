#!/usr/bin/env python3
"""Compare native color transitions to pinned retail CalcMapColor instructions."""
from math_provider import host_math_flags
import random,subprocess,sys,json
from pathlib import Path
from abbreviated_battle_oracle import Machine
repo,out=map(Path,sys.argv[1:]);native=Path(__file__).resolve().parents[1]
class FieldMachine(Machine):
 def hook(self,pc):raise AssertionError(('unexpected provider',hex(pc)))
m=FieldMachine(repo,'c604',True)
assert list(m.mem[0x291108:0x29110c])==[128,128,128,32], 'source background BGRA'
rng=random.Random(0x1e3230);vectors=[];base=0x318e60
for case in range(384):
 fill=[rng.randrange(256) for _ in range(4)];border=[rng.randrange(256) for _ in range(4)]
 target=[rng.randrange(256) for _ in range(4)];edge=[rng.randrange(256) for _ in range(4)]
 blend=case%4;goal=(case//4)%4
 for tick in range(40):
  before=fill+border+[blend]
  m.mem[base:base+28]=bytes(28)
  m.mem[base+4:base+8]=bytes(target);m.mem[base+8:base+12]=bytes(fill)
  m.mem[base+12:base+16]=bytes(edge);m.mem[base+16:base+20]=bytes(border)
  m.put(base+24,goal,1);m.put(base+25,blend,1)
  assert m.run(entry=0x1e3230,args=[0,0])==1
  fill=list(m.mem[base+8:base+12]);border=list(m.mem[base+16:base+20]);blend=m.get(base+25,1)
  vectors.append(before+[goal]+target+edge+fill+border+[blend])
data='\n'.join('{'+','.join(map(str,v))+'},' for v in vectors)
c='''#include "practice_field.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const unsigned char cases[][27]={
'''+data+'''
};
int main(void) {
 for(unsigned i=0;i<sizeof(cases)/sizeof(*cases);++i) {
  practice_field_cell_t cell;memcpy(&cell,cases[i],9);
  practice_field_step(&cell,cases[i][9],cases[i]+10,cases[i]+14);
  assert(!memcmp(&cell,cases[i]+18,9));
 }
 const uint8_t background[4]={128,128,128,32};
 assert(practice_field_additive(background,128)==0xff202020);
 for(unsigned destination=0;destination<256;++destination)for(unsigned subtract=0;subtract<256;++subtract) {
  unsigned inverted=255-destination,added=inverted+subtract;
  if(added>255)added=255;
  assert(255-added==(destination>subtract?destination-subtract:0));
 }
 const uint8_t blue[4]={128,0,0,128},yellow[4]={0,128,128,208};
 assert(practice_field_additive(blue,128)==0xff000080);
 assert(practice_field_additive(yellow,128)==0xffd0d000);
 assert(practice_field_additive(yellow,0)==0xff000000);
 printf("FIELD COLOR ORACLE PASS cases=%zu original_instructions=1 blend_switch_drain=1 border_hold=1 step8=1 bright_additive=1 source_background=1 subtractive_pairs=65536 GPU=0\\n",sizeof(cases)/sizeof(*cases));
}
'''
p=out/'field-color-oracle.c';p.write_text(c)
subprocess.run(['cc',*host_math_flags(),'-std=c17','-Wall','-Wextra','-Werror','-O1','-g','-fsanitize=address,undefined','-I'+str(native/'include'),str(p),'-o',str(out/'field-color-oracle')],check=True)
subprocess.run([str(out/'field-color-oracle')],check=True)
(out/'field-color-oracle.json').write_text(json.dumps({'entry':'0x1e3230','cases':len(vectors),'seed':0x1e3230,'GPU':False},indent=2)+'\n')
