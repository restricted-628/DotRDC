#!/usr/bin/env python3
"""Pinned practice setup and RH0 geometry -> bounded KOS chunk streams.
Rotations are signed integer turns, not floats. Rest-pose weights and node
scale propagation follow rhmodel.c/rhgeomex.c/rhmodelcpu.c. Idle joint palettes
are prepared offline; source mesh topology, UVs and skin bindings are retained.
"""
import argparse,hashlib,json,math,struct,zlib,subprocess
from pathlib import Path
from build_pvr_assets import dotr_rh2,twiddle,write_changed
from extract_data import ELF_SHA
from practice_motion import Skeleton, write_idle
from practice_material import scaled_material
from practice_normals import write_normals
from restrip_practice import optimize as native_chunks

SOURCE_PINS={'src/render/rhmodel.c': '02e98364a5a9d38b4cf574239dc173439b5ee498bc1bd9de3c647619d784f4db', 'src/render/rhgeomex.c': 'e1b52e3d4cabf700fdd852abae121459a3fefdc945f5ebd8dc9446a9e8ca9b5a', 'src/render/rhmodelcpu.c': '20d8d7a67413e61be398ed22b007e213d01c801787ae546acf0698e62ddaad75', 'src/battle/szmodel.c': '75df79614abd5adea0117b63fbb4415893010f47af0630e3ddce040bd7a9bd18', 'src/campaign/taku_camp_act.c': '9ef5ea947b0da072829abbf67d6e392b52b35359b4fc44005acc2ed1c5a1efde', 'src/duel/szduel_main.c': 'c147d9d43fda311a232e72a73aecf4263addbd8c1cb39bf65e8210075ede2529', 'src/duel/szduel_board.c': '87617d3d22026f450901a0f25abd0bc10ba5cada15d3ff81ddcedd91a8b447c5'}

def build(repo,disc,out):
 for name,digest in SOURCE_PINS.items():assert hashlib.sha256((repo/name).read_bytes()).hexdigest()==digest,name
 elf=(repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()==ELF_SHA
 ph=struct.unpack_from('<I',elf,28)[0];size,count=struct.unpack_from('<HH',elf,42)
 segs=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(count)]
 def read(a,n):
  s=next(s for s in segs if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4]);return elf[s[1]+a-s[2]:s[1]+a-s[2]+n]
 def word(a):return struct.unpack('<I',read(a,4))[0]
 decks=[struct.unpack('<41H',read(0x2d0970+d*82,82)) for d in (17,18)]
 leaders=[d[0]&1023 for d in decks];assert leaders==[60,0]
 terrain=list(read(0x2cee5c,49));assert set(terrain)=={7}
 sdk=repo.parent/'KOS-Experimental-github';baker=out/'bake-practice-lighting';native=Path(__file__).resolve().parents[1]
 subprocess.run(['cc','-std=gnu17','-O2','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-lighting-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-I'+str(sdk/'addons/include'),str(native/'tools/bake_practice_lighting.c'),str(sdk/'kernel/arch/dreamcast/hardware/pvr/pvr_lighting.c'),'-lm','-o',str(baker)],check=True)
 # lRhModel_SetMaterialIntensity scales material RGB[0:3] by value[1]
 # and RGB[4:7] by value[0]. Raw preset order is diffuse,ambient,overall.
 diffuse_gain,ambient_gain,overall_gain=struct.unpack('<3f',read(0x291000,12))
 light_colors=struct.unpack('<3f',read(0x291024,12))
 assert not any(struct.unpack('<3f',read(a,12))[i] for a in (0x291054,0x291084) for i in range(3)), 'Additional stage lights need baking support'
 light_angles=struct.unpack('<3i',read(0x291030,12));ax,ay,az=[v*math.tau/65536 for v in light_angles];assert az==0
 light_direction=(math.cos(ax)*math.sin(ay),-math.sin(ax),math.cos(ax)*math.cos(ay))
 textures=[];models=[];dedup={};sources=[]
 all_cards=set(v&4095 for d in range(17,23) for v in struct.unpack('<41H',read(0x2d0970+d*82,82)))
 extra_cards=[156,21,5,22,169,100,631,626,3,160,130,157]
 extra_cards+=sorted(c for c in all_cards if c<683 and c not in leaders+extra_cards)
 # Append the standalone lessons' models without renumbering the campaign cards.
 late_cards={v&4095 for d in range(23,27) for v in struct.unpack('<41H',read(0x2d0970+d*82,82))}
 extra_cards+=sorted(c for c in late_cards if c<683 and c not in leaders+extra_cards)
 def tex(b,r):
  rgba=dotr_rh2.rgba_pixels(b,r,True,True,False);width,height=r.width,r.height
  # Enlarge undersized images with point replication so every upload can
  # use whole GD-ROM sectors and the authored normalized UVs still apply.
  while width*height<1024:
   if width<=height:
    rgba=b''.join(rgba[i:i+4]*2 for i in range(0,len(rgba),4));width*=2
   else:
    rgba=b''.join(rgba[i:i+4*width]*2 for i in range(0,len(rgba),4*width));height*=2
  key=(width,height,rgba)
  if key in dedup:return dedup[key]
  words=[]
  for rr,g,bb,a in zip(*[iter(rgba)]*4):
   c=[(v*31+127)//255 for v in (rr,g,bb)]
   assert tuple(v*255//31 for v in c)==(rr,g,bb) and a in (0,255),(rr,g,bb,a)
   words.append(((a==255)<<15)|(c[0]<<10)|(c[1]<<5)|c[2])
  payload=twiddle(words,width,height);assert len(payload)%2048==0
  i=len(textures);dedup[key]=i;name=f'PRT{i:02d}.PVR';write_changed(out/'disc/ASSETS'/name,payload)
  textures.append(dict(opaque=all(words[i]&32768 for i in range(len(words))),source_model=sources[-1]['name'],source_texture_offset=r.offset,path='/cd/ASSETS/'+name,bytes=len(payload),crc=zlib.crc32(payload),width=width,height=height));return i
 def decode(b,name,file,offset):
  original=b
  h=struct.unpack_from('<28I',b);assert h[0]==0x304852 and h[3]<=len(b)
  b=b[:h[3]];sources.append(dict(file=file,offset=offset,name=name,bytes=len(b),sha256=hashlib.sha256(b).hexdigest()))
  ident=[[1.,0,0,0],[0,1.,0,0],[0,0,1.,0],[0,0,0,1.]]
  def mul(a,b):return [[sum(a[i][k]*b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]
  def vec(m,v,w=1):return [sum(m[i][j]*v[j] for j in range(3))+m[i][3]*w for i in range(3)]
  matrices={};seen=set()
  def node(o,parent,ps):
   assert o not in seen and o+52<=h[5];seen.add(o)
   sx,sy,sz,flags,mat,rx,ry,rz,child,tx,ty,tz,nxt=struct.unpack_from('<3fHH3iI3fI',b,h[4]+o)
   m=[r[:] for r in ident]
   if not flags&2:
    ax,ay,az=[(v&65535)*math.tau/65536 for v in (rx,ry,rz)];cx,cy,cz=map(math.cos,(ax,ay,az));xx,yy,zz=map(math.sin,(ax,ay,az))
    m[:3]=[[cy*cz,cz*xx*yy-cx*zz,cz*cx*yy+xx*zz,0],[cy*zz,zz*xx*yy+cx*cz,zz*cx*yy-xx*cz,0],[-yy,xx*cy,cx*cy,0]]
   if not flags&1:
    for i,t in enumerate((tx,ty,tz)):m[i][3]=t*ps[i]
   world=mul(parent,m);sc=ps if flags&4 else [ps[i]*v for i,v in enumerate((sx,sy,sz))]
   if mat:
    mm=[r[:] for r in world]
    for i in range(3):
     for j in range(3):mm[i][j]*=sc[j]
    assert mat not in matrices;matrices[mat]=mm
   if child:node(child&0xfffffff,world,sc)
   if nxt:node(nxt&0xfffffff,parent,ps)
  node(0,ident,[1,1,1])
  reference=Skeleton(original).palette()
  assert matrices.keys()==reference.keys()
  assert all(abs(matrices[j][r][c]-reference[j][r][c])<1e-7 for j in matrices for r in range(4) for c in range(4))
  base=h[14];nt,binds=struct.unpack_from('<II',b,base);recs={r.offset:r for r in dotr_rh2.records(b)};bindings={}
  for i in range(nt):
   off=struct.unpack_from('<I',b,base+16+i*16)[0];n,ptr=struct.unpack_from('<II',b,base+binds+i*8)
   if not off and not n:continue
   t=tex(b,recs[off])
   for j in range(n):bindings[struct.unpack_from('<I',b,base+ptr+4*j)[0]]=t
  bake=name.startswith(("PRFIELD","PRSTAGE"))
  vertices=[];influences=[];normals=[];materials=[];poly=[];vlookup={};strips=sharedcount=0;maxstrip=0;used_textures=set();material_alphas=set()
  for packet,section in ((6,2),(10,4)):
   pos=h[packet]+((struct.unpack_from('<I',b,h[packet]+4)[0]&0xfffffff) if packet==6 else 0);end=h[packet]+h[packet+1];texture=None;vu={};vu_joint={};alpha=255;material=(0.,)*12
   while pos<end:
    tag,ref,vif0,vif1=struct.unpack_from('<4I',b,pos)
    if tag==0x10000008:texture=bindings[(section<<28)|(pos-h[packet]+0x70)];pos+=0x90
    elif tag==0x10000003:
     material=struct.unpack_from('<12f',b,pos+16);assert math.isfinite(material[7]) and 0<=material[7]<=128,(name,material)
     material_alphas.add(material[7]);alpha=round(int(material[7])*255/128);pos+=0x40
    elif tag==0x10000000:pos+=16
    elif tag>>28==3:
     if vif1==0:
      assert ref>>28==section+1 and texture is not None
      p=h[packet+2]+(ref&0xfffffff);stop=p+(tag&65535)*16
      assert h[packet+2]<=p<stop<=h[packet+2]+h[packet+3]
      while p<stop:
       if struct.unpack_from('<I',b,p)[0]==0:p+=4;continue
       assert p+16<=stop
       a,n,prim,regs=struct.unpack_from('<4I',b,p)
       count=n&32767;shared=bool(regs&32768)
       gouraud_prim=prim|0x40000 # GIF PRIM.IIP in the third packet word
       flat=prim!=gouraud_prim
       assert 3<=count<=256 and gouraud_prim in ((0x301e4000,0x30164000) if section==2 else (0x303e4000,0x30364000)),(name,count,hex(prim),section)
       sharedcount+=shared;strips+=1;maxstrip=max(maxstrip,count);q=p+(20 if shared else 24);entries=[]
       assert q<=stop
       if not shared:mat=struct.unpack_from('<I',b,p+16)[0]
       for k in range(count):
        skin=[];normal_skin=[]
        if shared:
         assert q+6<=stop
         u,v,nw=struct.unpack_from('<hhH',b,q);q+=6;xyz=[0.,0.,0.];weights=0;assert 1<=nw<=16
         assert q+18*nw<=stop
         for j in range(nw):
          mat,w,_,nx,ny,nz,x,y,z=struct.unpack_from('<HH7h',b,q);q+=18;weights+=w
          skin.append((vu_joint[mat],w,(x,y,z)))
          normal_skin.append((vu_joint[mat],(nx,ny,nz)))
          point=vec(vu[mat],(x,y,z))
          for c in range(3):xyz[c]+=point[c]*w/4096
         # lRhModelCpu_CalcSharedPoint accumulates unsigned weights and divides by W.
         assert weights>0,(name,weights)
         xyz=[v*4096/weights for v in xyz]
        else:
         assert q+18<=stop
         u,v,one,nx,ny,nz,x,y,z=struct.unpack_from('<9h',b,q);q+=18;xyz=vec(vu[mat],(x,y,z));skin.append((vu_joint[mat],4096,(x,y,z)))
         normal_skin.append((vu_joint[mat],(nx,ny,nz)))
        packed=struct.pack('<3f',*xyz)
        if bake:
         assert not shared, 'Static terrain has unexpected deformation weights'
         # These field rest matrices have uniform scales. Transform direction,
         # then normalize before feeding the checked host lighting API.
         matrix=vu[mat];lengths=[sum(matrix[r][c]**2 for r in range(3)) for c in range(3)]
         assert max(lengths)-min(lengths)<1e-4
         normal=vec(matrix,(nx,ny,nz),0);length=math.sqrt(sum(v*v for v in normal));assert length>0
         normal=[v/length for v in normal]
         lit_material=scaled_material(material,(diffuse_gain,ambient_gain,overall_gain))
         sample=struct.pack('<10f',*normal,*[v/128 for v in lit_material[:3]],*[v/128*light_colors[i] for i,v in enumerate(lit_material[4:7])],(alpha/255 if section==4 else 1.))
         packed+=sample

        lit_material=scaled_material(material,(diffuse_gain,ambient_gain,overall_gain))
        light_material=tuple(v/128 for v in lit_material[:3])+tuple(v/128*light_colors[i] for i,v in enumerate(lit_material[4:7]))
        assert all(math.isfinite(v) and v>=0 for v in light_material)
        key=packed if bake else (packed,tuple(skin),tuple(normal_skin),light_material)
        if key not in vlookup:
         vlookup[key]=len(vertices);vertices.append(packed);influences.append(skin);normals.append(normal_skin);materials.append(light_material)
        # Preserve the source's signed 4.12 UV exactly through UV_FLOAT.
        uv=struct.unpack('<4H',struct.pack('<2f',u/4096,v/4096));entries.extend((vlookup[key],*uv))
       # Retain authored opacity in compact diffuse state. Use the fork's
       # blend/pass routing rather than submitting translucent strips as PT.
       used_textures.add(texture);color=((alpha if section==4 else 255)<<24)|0xffffff
       blend=(4<<3)|5 if section==4 else (1<<3)
       flags=0x90|(0x20 if flat else 0)|(8 if section==4 or not textures[texture]['opaque'] else 0)
       poly.extend((17|(blend<<8),2,color&65535,color>>16,8,texture,84|(flags<<8),2+len(entries),1,count,*entries))
       p=(q+3)&~3
       if n&32768:p+=4
      assert p==stop
     else:
      assert ref>>28==section and vif1>>24==0x6c and (ref&15)==0
      vu[vif1&1023]=matrices[(ref&0xfffffff)//16];vu_joint[vif1&1023]=(ref&0xfffffff)//16
     pos+=16
    else:raise ValueError((name,hex(pos),hex(tag)))
   assert pos==end
  assert len(vertices)<65536
  if bake:
   samples=b''.join(v[12:] for v in vertices)
   colors=subprocess.check_output([str(baker)],input=struct.pack('<3f',*light_direction)+samples)
   assert len(colors)==len(vertices)*4
   vertices=[v[:12]+colors[i*4:i*4+4] for i,v in enumerate(vertices)]
  # Split vertex records at the format's 16-bit record-length bound.
  vb=bytearray();stride=4 if bake else 3

  for start in range(0,len(vertices),12000):
   block=vertices[start:start+12000];vb+=struct.pack('<II',(35 if bake else 34)|((1+len(block)*stride)<<16),start|(len(block)<<16))+b''.join(block)
  vb+=struct.pack('<I',255);poly.append(255);pb=struct.pack('<'+'H'*len(poly),*poly)
  path=name+'.CHK';payload=struct.pack('<II',len(vb)//4,len(poly))+vb+pb
  payload,strip_preparation=native_chunks(payload,256)
  native_vertex_words,native_polygon_words=struct.unpack_from('<II',payload)
  assert native_vertex_words==len(vb)//4
  strips=strip_preparation['after']['strips'];maxstrip=strip_preparation['after']['max_strip']
  write_changed(out/'disc/ASSETS'/path,payload)
  positions=[struct.unpack('<3f',v[:12]) for v in vertices];lo=[min(v[i] for v in positions) for i in range(3)];hi=[max(v[i] for v in positions) for i in range(3)];center=[(a+b)/2 for a,b in zip(lo,hi)];radius=max(math.dist(center,v) for v in positions)+.01
  # The shared Crush terrain slot has a retail MOT. Its mesh colors retain
  # the prepared stage lighting while the pose uses the ordinary chunk path.
  animation=write_idle(original,influences,out/'disc/ASSETS'/(name+'.ANM')) if not bake or name=='PRFIELD9' else None
  normal_lighting=None if bake else write_normals(original,influences,normals,materials,animation,out/'disc/ASSETS'/(name+'.NML'))
  models.append(dict(animation=animation,normal_lighting=normal_lighting,lighting_baked=bake,textures=sorted(used_textures),material_alphas=sorted(material_alphas),path='/cd/ASSETS/'+path,bytes=len(payload),crc=zlib.crc32(payload),vertex_words=native_vertex_words,polygon_words=native_polygon_words,center=center,radius=radius,bounds=[lo,hi],vertices=len(vertices),strips=strips,source_shared_strips=sharedcount,max_strip=maxstrip,native_strip_preparation=strip_preparation))
 for card in leaders:
  with (disc/'DATA/MONSTER.MRG').open('rb') as f:f.seek(card<<20);b=f.read(1<<20)
  decode(b,f'PRM{card:03d}','DATA/MONSTER.MRG',card<<20)
 idx=38;start,end=struct.unpack('<II',read(0x292a50+idx*4,8));offset=word(word(0x292e80+idx*4)+7*4)
 with (disc/'DATA/MODEL.MRG').open('rb') as f:f.seek(start+offset);b=f.read(end-start-offset)
 decode(b,'PRFIELD','DATA/MODEL.MRG',start+offset)
 # First scripted summon; retain the meadow at model index 2.
 for card in extra_cards:
  with (disc/'DATA/MONSTER.MRG').open('rb') as f:f.seek(card<<20);b=f.read(1<<20)
  decode(b,f'PRM{card:03d}','DATA/MONSTER.MRG',card<<20)
 # Labyrinth tile used by lesson two's summon-space demonstration.
 offset=word(word(0x292e80+idx*4)+8*4)
 with (disc/'DATA/MODEL.MRG').open('rb') as f:f.seek(start+offset);b=f.read(end-start-offset)
 decode(b,'PRFIELD8','DATA/MODEL.MRG',start+offset)
 wall_model=len(models)-1
 # SzDuel_SetupDuel loads merge group0/set0. Verify slot identity, then
 # prepare its five static stage pieces with the same native stream tools.
 stage_first=len(models);stage_index=struct.unpack('<H',read(0x292ba4,2))[0]
 assert stage_index==0 and word(0x292ca0)==0 and word(0x292d40)==5 and word(0x292de0)==5
 stage_start,stage_end=struct.unpack('<II',read(0x292a50,8))
 for slot in range(5):
  offset=word(word(0x292e80)+slot*4)
  with (disc/'DATA/MODEL.MRG').open('rb') as f:f.seek(stage_start+offset);b=f.read(stage_end-stage_start-offset)
  decode(b,f'PRSTAGE{slot}','DATA/MODEL.MRG',stage_start+offset)

 # Preserve all existing card, stage and wall model indices. Additional
 # terrain uses the same authored group-6/set-0 board catalog as meadow.
 terrain_models=[None]*10
 terrain_models[7]=2
 terrain_models[8]=wall_model
 terrain_start,terrain_end=struct.unpack('<II',read(0x292a50+idx*4,8))
 terrain_offsets=word(0x292e80+idx*4)
 assert word(0x292de0+idx*4)>=10
 for field in range(10):
  if terrain_models[field] is not None:continue
  offset=word(terrain_offsets+field*4)
  with (disc/'DATA/MODEL.MRG').open('rb') as f:
   f.seek(terrain_start+offset);b=f.read(terrain_end-terrain_start-offset)
  terrain_models[field]=len(models)
  decode(b,f'PRFIELD{field}','DATA/MODEL.MRG',terrain_start+offset)

 # Append campaign models after the existing practice and stage slots.
 # Unsupported source packets keep a playable field-card representation.
 present=set(leaders+extra_cards)
 campaign_cards={v&4095 for d in (*range(17),*range(27,42),46,48,49,50) for v in struct.unpack('<41H',read(0x2d0970+d*82,82))}
 # Campaign rituals and equips can produce cards outside the deck lists.
 campaign_cards.update((2,10,76,145,220,422,427,488,501))
 campaign_models=[];missing_models=[]
 with (disc/'DATA/MONSTER.MRG').open('rb') as f:
  for card in sorted(campaign_cards-present):
   if card>=683 or card==0x29f:continue
   before=len(textures);source_count=len(sources)
   f.seek(card<<20);b=f.read(1<<20)
   try:decode(b,f'PRM{card:03d}','DATA/MONSTER.MRG',card<<20)
   except (AssertionError,ValueError,IndexError,KeyError,struct.error) as e:
    missing_models.append((card,str(e)));del textures[before:];del sources[source_count:]
    for key in [k for k,v in dedup.items() if v>=before]:del dedup[key]
   else:campaign_models.append(card)

 # Reserve palette bank 2 for the persistent font. Greedy largest-first
 # exact-color packing keeps all palette updates outside submitted frames.
 palettes=[[],[]]
 for t in sorted(textures,key=lambda t:t['bytes'],reverse=True):
  path=out/'disc'/t['path'][4:];raw=path.read_bytes();words=struct.unpack('<'+'H'*(len(raw)//2),raw);colors=list(dict.fromkeys(words))
  options=[(len(set(colors)-set(p)),k) for k,p in enumerate(palettes) if len(set(colors)|set(p))<=256]
  t['format']=1;t['bank']=0
  if options:
   _,bank=min(options);palette=palettes[bank]
   for c in colors:
    if c not in palette:palette.append(c)
   lookup={c:i for i,c in enumerate(palette)};payload=bytes(lookup[c] for c in words)
   write_changed(path,payload);t.update(bytes=len(payload),crc=zlib.crc32(payload),format=0,bank=(0,1,3)[bank])
 def expand(c):
  return ((255 if c&32768 else 0)<<24)|(((c>>10)&31)*255//31<<16)|(((c>>5)&31)*255//31<<8)|((c&31)*255//31)
 header='#pragma once\n#include <stdint.h>\n'
 header+='typedef struct {const char *path;unsigned bytes,crc,width,height,format,bank;} practice_texture_t;\n'
 header+='typedef struct {const char *path;unsigned bytes,crc,vwords,pwords;float center[3],radius,min_y;} practice_model_t;\n'
 header+=f'#define PRACTICE_TEXTURE_COUNT {len(textures)}\n#define PRACTICE_MODEL_COUNT {len(models)}\n#define PRACTICE_STRIP_MAX {max(m["max_strip"] for m in models)}\n'
 header+='static const practice_texture_t practice_textures[]={'+','.join('{"'+a['path']+'",'+','.join(str(a[k])+'u' for k in ('bytes','crc','width','height','format','bank'))+'}' for a in textures)+'};\n'
 def fl(v):return f'{v:.9e}f'
 header+='static const practice_model_t practice_models[]={'+','.join('{"'+m['path']+'",'+','.join(str(m[k])+'u' for k in ('bytes','crc','vertex_words','polygon_words'))+',{'+','.join(map(fl,m['center']))+'},'+fl(m['radius'])+','+fl(m['bounds'][0][1])+'}' for m in models)+'};\n'
 header+='static const float practice_model_bounds[PRACTICE_MODEL_COUNT][2][3]={'+','.join('{'+','.join('{'+','.join(fl(v+(-.01 if side==0 else .01)) for v in bounds)+'}' for side,bounds in enumerate(m['bounds']))+'}' for m in models)+'};\n'
 rows=[0];indices=[]
 for model in models:
  indices.extend(model['textures']);rows.append(len(indices))
 header+='static const uint16_t practice_model_texture_row[]={'+','.join(map(str,rows))+'};\n'
 header+='static const uint16_t practice_model_texture_index[]={'+','.join(map(str,indices))+'};\n'
 # Keep the host fixture interface without allocating a quadratic table on SH-4.
 header+='#ifndef __DREAMCAST__\nstatic const unsigned char practice_model_textures[PRACTICE_MODEL_COUNT][PRACTICE_TEXTURE_COUNT]={'+','.join('{'+','.join(f'[{i}]=1' for i in m['textures'])+'}' for m in models)+'};\n#endif\n'
 catalog='#pragma once\nstatic const unsigned practice_cards[]={'+','.join(map(str,leaders+[999]+extra_cards+[999]*(len(models)-len(campaign_models)-len(extra_cards)-3)+campaign_models))+'};\n#define PRACTICE_WALL_MODEL '+str(wall_model)+'\n#define PRACTICE_STAGE_FIRST '+str(stage_first)+'\n#define PRACTICE_STAGE_COUNT 5\nstatic const unsigned practice_terrain_models[10]={'+','.join(map(str,terrain_models))+'};\n'
 write_changed(out/'generated/practice_catalog.h',catalog.encode())
 header+='static const uint32_t practice_palettes[3][256]={'+','.join('{'+','.join(str(expand(c))+'u' for c in p+[0]*(256-len(p)))+'}' for p in palettes)+'};\n'
 write_changed(out/'generated/practice_assets.h',header.encode())
 motion_header='#pragma once\nstatic const struct {const char *path;unsigned bytes,crc,vertices,frames;} practice_animations[]={\n'
 for m in models:
  a=m['animation'];motion_header+=('{\"'+a['path']+'\",'+','.join(str(a[k])+'u' for k in ('bytes','crc','vertices','frames'))+'},\n') if a else '{0,0,0,0,0},\n'
 motion_header+='};\n#define PRACTICE_NORMAL_LIGHTING 1\n'
 motion_header+='static const float practice_light_direction[3]={'+','.join(fl(v) for v in light_direction)+'};\n'
 motion_header+='static const struct {const char *path;unsigned bytes,crc;} practice_normal_assets[]={\n'
 for m in models:
  a=m['normal_lighting'];motion_header+=('{"'+a['path']+'",'+str(a['bytes'])+'u,'+str(a['crc'])+'u},\n') if a else '{0,0,0},\n'
 write_changed(out/'generated/practice_motion_assets.h',(motion_header+'};\n').encode())
 setup='#pragma once\nstatic const unsigned char practice_terrain[49]={'+','.join(map(str,terrain))+'};\n'
 write_changed(out/'generated/practice_data.h',setup.encode())
 report=dict(elf_sha256=ELF_SHA,source_pins=SOURCE_PINS,decks=decks,leaders=leaders,terrain=terrain,sources=sources,models=models,textures=textures,palettes=palettes,texture_bytes=sum(t['bytes'] for t in textures),geometry_bytes=sum(m['bytes'] for m in models),lighting=dict(method='host pvr_lighting_prepare and pvr_lighting_apply_prepared',sdk_source_sha256=hashlib.sha256((sdk/'kernel/arch/dreamcast/hardware/pvr/pvr_lighting.c').read_bytes()).hexdigest(),angles=light_angles,direction=light_direction,color=light_colors,gains=[ambient_gain,diffuse_gain,overall_gain],gain_order=['ambient','diffuse','overall'],source_intensity_order=['diffuse','ambient','overall'],material_scale_entry='0x212250',models=[i for i,m in enumerate(models) if m['lighting_baked']]),limits=['Slot0 idle joint palettes, skin bindings and conservative pose bounds prepared offline. Runtime skin/packet checks are separate from PS2 visual parity. Summon/battle motion and monster lighting remain unfinished; terrain lighting uses KOS clamped diffuse.'])
 report['campaign_models']=campaign_models
 report['campaign_unadmitted_models']=missing_models
 write_changed(out/'practice-provenance.json',(json.dumps(report,indent=2)+'\n').encode());print('DUEL ASSETS',report['geometry_bytes'],'geometry bytes',report['texture_bytes'],'texture bytes',len(models),'models',len(missing_models),'campaign models missing')
 from pack_practice_textures import pack
 pack(out)
 from pack_compact_practice import pack as pack_compact
 pack_compact(out,sdk)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path);a=p.parse_args();build(a.repo,a.disc,a.out)
