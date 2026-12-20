"""Losslessly repack prepared world textures without rebuilding their meshes."""
from pathlib import Path
import hashlib,json,re,struct,sys,zlib
from pvr_vq_palette import encode,decode
from build_pvr_assets import write_changed

def pack(out):
 out=Path(out);manifest=out/'practice-provenance.json';report=json.loads(manifest.read_text())
 count=0;saved=0
 for a in report['textures']:
  path=out/'disc'/a['path'][4:];raw=path.read_bytes()
  assert len(raw)==a['bytes'] and zlib.crc32(raw)==a['crc']
  if a.get('vq_palette'):
   assert hashlib.sha256(decode(raw)).hexdigest()==a['unpacked_sha256']
  else:
   a['vq_palette']=False
   if a['format'] and max(a['width'],a['height'])<=512:
    words=struct.unpack('<'+'H'*(len(raw)//2),raw)
    if len(set(words))<=256 and 2048+len(raw)//2<len(raw):
     payload=encode(raw);assert decode(payload)==raw
     a.update(vq_palette=True,unpacked_bytes=len(raw),unpacked_sha256=hashlib.sha256(raw).hexdigest(),bytes=len(payload),crc=zlib.crc32(payload))
     write_changed(path,payload)
  a['hardware_width']=a['width']*(2 if a['vq_palette'] else 1)
  a['hardware_height']=a['height']*(2 if a['vq_palette'] else 1)
  if a['vq_palette']:count+=1;saved+=a['unpacked_bytes']-a['bytes']
 header=out/'generated/practice_assets.h';text=header.read_text()
 text,n=re.subn(r'typedef struct \{const char \*path;unsigned bytes,crc,width,height,format,bank(?:,vq_palette)?;\} practice_texture_t;',
  'typedef struct {const char *path;unsigned bytes,crc,width,height,format,bank,vq_palette;} practice_texture_t;',text);assert n==1
 table='static const practice_texture_t practice_textures[]={'+','.join('{"'+a['path']+'",'+','.join(str(int(a[k]))+'u' for k in ('bytes','crc','width','height','format','bank','vq_palette'))+'}' for a in report['textures'])+'};'
 text,n=re.subn(r'static const practice_texture_t practice_textures\[\]=\{[^\n]*\};',lambda _:table,text);assert n==1
 write_changed(header,text.encode());report['texture_bytes']=sum(a['bytes'] for a in report['textures'])
 report['vq_palette']={'eligible_textures':count,'catalog_bytes_saved':saved,'method':'Exact16-bit per-texture VQ palettes; doubled hardware dimensions, unchanged normalized UVs, point sampling','limits':'Catalog sum is not simultaneous residency; no GPU proof'}
 write_changed(manifest,(json.dumps(report,indent=2)+'\n').encode())
 print(f'WORLD VQ PACK PASS textures={count} catalog_saved_bytes={saved} lossless=1 geometry_unchanged=1')

if __name__=='__main__':pack(sys.argv[1])
