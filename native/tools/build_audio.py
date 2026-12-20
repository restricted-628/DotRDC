"""Prepare retail PCM and selected PS2 effects for AICA playback."""
import argparse, hashlib, json, os, shutil, struct, subprocess, tempfile, wave
from contextlib import nullcontext
from pathlib import Path
from pcm_resample import resample
from effect_cues import read_cues
p=argparse.ArgumentParser()
p.add_argument('disc',type=Path)
p.add_argument('out',type=Path)
p.add_argument('--wav2adpcm',default=shutil.which('wav2adpcm'))
a=p.parse_args()
if not a.wav2adpcm and 'KOS_BASE' in os.environ:
 a.wav2adpcm=Path(os.environ['KOS_BASE'])/'utils/wav2adpcm/wav2adpcm'
if not a.wav2adpcm or not Path(a.wav2adpcm).is_file():
 p.error('build the KOS wav2adpcm utility and provide its path with --wav2adpcm')
out=a.out/'disc/audio';out.mkdir(parents=True,exist_ok=True)
irx=(a.disc/'IOP/KCEJEAST.IRX').read_bytes()
assert hashlib.sha256(irx).hexdigest()=='82a79753314a35b574592c70d64a1395f10e2e6104098467140ee564438f78b7'
sh=struct.unpack_from('<I',irx,32)[0];sz,n=struct.unpack_from('<HH',irx,46)
sections=[struct.unpack_from('<10I',irx,sh+i*sz) for i in range(n)]
s=next(s for s in sections if s[3]<=0x13160 and 0x13160+3072<=s[3]+s[5] and s[1]==1)
table=struct.unpack_from('<1536H',irx,s[4]+0x13160-s[3]);assert table[0]==4096
report={'music':[],'effects':[]}
for ident in (2,3,4,7,8,24,25,26,27,28,29,30,31,32,33,34,35,40,43):
 src=next((a.disc/'SOUND/BGM').glob(f'*/{ident:04}.PCM'));b=src.read_bytes();size,frames,start,end=struct.unpack_from('<4I',b)
 assert size==frames*4 and 0x800+size<=len(b) and 0<=start<=end<=frames
 (out/f'{ident:04}.pcm').write_bytes(b)
 report['music'].append(dict(id=ident,bytes=len(b),frames=frames,loop=[start,end],rate=24000,sha256=hashlib.sha256(b).hexdigest()))
coef=((0,0),(60,0),(115,-52),(98,-55),(122,-60))
cue_ids={sample for _,_,sample in read_cues(a.disc/'SOUND/CARD/SECTL.MRG')}
for bank,path,ids in (
    (0,'SYSTEM/SYSTEM0.GRP',(0,1,2,3,4,5,6,7,8,9,16,17,19,29,34,35,36,37,38,39,40)),
    # The field and hand combination scripts call these directly. SECTL
    # has empty records for C536–C542 and C600.
    (1,'CARD/CARD00.GRP',sorted(cue_ids|{45,56,57,58,59,60,65,66,74,75,76,77,78,79,84,85,86})),
):
 b=(a.disc/'SOUND'/path).read_bytes();count,size=struct.unpack_from('<II',b)
 offsets=[struct.unpack_from('<H',b,8+i*8+6)[0]*16 for i in range(count)]+[size]
 # Effect IDs may alias or point backward in the shared sample bank (e.g.
 # SYSTEM0 IDs2/8/9). The next ID is not the end of the current sample.
 boundaries=sorted(set(offsets));ends=dict(zip(boundaries,boundaries[1:]))
 assert boundaries[-1]==size and 0x800+size<=len(b)
 for ident in ids:
  meta=b[8+ident*8:16+ident*8];note=meta[5];fine=meta[4]&127;delta=note-60
  pitch=table[(delta%12)*128+fine]
  pitch=(pitch<<(delta//12)) if delta>=0 else (pitch>>((-delta+11)//12))
  pitch=((pitch&65535)*147)//160;rate=round(48000*pitch/4096)
  samples=[];h1=h2=0;ended=False
  for pos in range(0x800+offsets[ident],0x800+ends[offsets[ident]],16):
   block=b[pos:pos+16];shift=block[0]&15;pred=block[0]>>4;flags=block[1]
   assert pred<5 and shift<=12
   for value in block[2:]:
    for nib in (value&15,value>>4):
     v=(((nib if nib<8 else nib-16)<<12)>>shift)+((h1*coef[pred][0]+h2*coef[pred][1]+32)>>6)
     v=max(-32768,min(32767,v));samples.append(v);h2=h1;h1=v
   if flags&1:ended=True;break
  assert ended and not flags&2, (bank,ident,'loop requires explicit lifetime')
  source_rate,source_frames=rate,len(samples)
  if len(samples)>65534:
   # Thunder retains its duration but fits the AICA one-shot sample limit.
   # Filtering is done here, never by the SH-4 audio worker.
   rate=min(8000,65534*source_rate//source_frames)
   samples=resample(samples,source_rate,rate)
  assert len(samples)<=65534
  name=f'{bank}-{ident}.wav'
  # Keep the two added long Destiny Draw cues resident without displacing
  # existing effects. AICA decodes their native ADPCM during playback.
  adpcm=bank==0 and ident in (36,37)
  if adpcm:
   # Two samples per byte and an even RIFF chunk length.
   samples.extend([0]*(-len(samples)%4))
  with (tempfile.TemporaryDirectory() if adpcm else nullcontext(out)) as destination:
   pcm_path=Path(destination)/name
   with wave.open(str(pcm_path),'wb') as w:
    w.setparams((1,2,rate,0,'NONE',''))
    w.writeframes(struct.pack('<'+'h'*len(samples),*samples))
   if adpcm:
    subprocess.run([a.wav2adpcm,'-t',pcm_path,out/name],check=True)
    encoded=(out/name).read_bytes()
    data_size=len(samples)//2
    assert encoded[:4]==b'RIFF' and encoded[36:40]==b'data'
    assert struct.unpack_from('<HHI',encoded,20)==(0x14,1,rate)
    assert struct.unpack_from('<I',encoded,40)[0]==data_size==len(encoded)-44
  report['effects'].append(dict(bank=bank,id=ident,rate=rate,frames=len(samples),source_rate=source_rate,source_frames=source_frames,encoding='aica_adpcm' if adpcm else 'pcm16',sample_bytes=len(samples)//2 if adpcm else len(samples)*2,volume=min(255,(((meta[0]<<7)|255)*255)//16383),path='/cd/audio/'+name,source_sha256=hashlib.sha256(b).hexdigest()))
report['sfx_sample_bytes']=sum(x['sample_bytes'] for x in report['effects'])
(a.out/'audio-assets.json').write_text(json.dumps(report,indent=2)+'\n')
(a.out/'generated/audio_assets.h').write_text('static const struct {int bank,id,volume;unsigned rate,frames;const char *path;} audio_assets[]={\n'+''.join('{%d,%d,%d,%d,%d,"%s"},\n'%(x['bank'],x['id'],x['volume'],x['rate'],x['frames'],x['path']) for x in report['effects'])+'};\n')
print('Audio assets:',len(report['music']),'tracks,',len(report['effects']),'effects,',report['sfx_sample_bytes'],'SFX sample bytes')
