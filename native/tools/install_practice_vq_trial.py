"""Install an explicitly selected VQ trial into a separate prepared build.

Blue-Eyes textures share one sector-aligned DMA bundle. Offsets remain 32-byte
aligned; terrain has its own reservation and sector padding. No runtime codec.
"""
from pathlib import Path
import json,re,sys,zlib
from build_pvr_assets import write_changed

def install(source,trial,out,entries):
    source,trial,out=map(Path,(source,trial,out));entries=int(entries)
    assert source.resolve()!=out.resolve() and entries in (64,128,256)
    report=json.loads((source/'practice-provenance.json').read_text())
    trials=json.loads((trial/'vq-trials.json').read_text())['results']
    selected=[r for r in trials if r['entries']==entries];assert len(selected)==5
    groups=[];owners={};offsets={};codebooks={}
    for model,name in (('PRM000','CVQBLUE.PVR'),('PRFIELD','CVQFIELD.PVR')):
        rows=[r for r in selected if r['model']==model];owner=min(r['index'] for r in rows)
        bundle=bytearray();members=[]
        for row in rows:
            i=row['index'];a=report['textures'][i];offset=len(bundle);assert not offset%32
            payload=Path(row['payload']).read_bytes();assert len(payload)==row['bytes']
            bundle.extend(payload);owners[i]=owner+1;offsets[i]=offset;codebooks[i]=entries
            a.update(path='/cd/ASSETS/'+name,bytes=len(payload),crc=zlib.crc32(payload),vq_palette=False,vq_entries=entries,bundle_offset=offset,filter='bilinear',hardware_width=a['width'],hardware_height=a['height'],psnr_db=row['psnr_db'])
            members.append(i)
        unpadded=len(bundle);bundle.extend(bytes((-len(bundle))%2048))
        write_changed(out/'disc/ASSETS'/name,bundle)
        groups.append(dict(owner=owner,path='/cd/ASSETS/'+name,bytes=len(bundle),crc=zlib.crc32(bundle),payload_bytes=unpadded,members=members))
    text=(source/'generated/practice_assets.h').read_text()
    table='static const practice_texture_t practice_textures[]={'+','.join('{"'+a['path']+'",'+','.join(str(int(a[k]))+'u' for k in ('bytes','crc','width','height','format','bank','vq_palette'))+'}' for a in report['textures'])+'};'
    text,n=re.subn(r'static const practice_texture_t practice_textures\[\]=\{[^\n]*\};',lambda _:table,text);assert n==1
    extra='\n#define PRACTICE_COMPACT_VQ 1\n'
    for name,values in (('entries',codebooks),('owner',owners),('offset',offsets)):
        extra+='static const unsigned practice_vq_'+name+'[PRACTICE_TEXTURE_COUNT]={'+','.join(f'[{i}]={v}' for i,v in values.items())+'};\n'
    extra+='static const struct {const char *path;unsigned bytes,crc;} practice_vq_bundles[PRACTICE_TEXTURE_COUNT]={'+','.join('['+str(g['owner'])+']={"'+g['path']+'",'+str(g['bytes'])+'u,'+str(g['crc'])+'u}' for g in groups)+'};\n'
    write_changed(out/'generated/practice_assets.h',(text+extra).encode())
    report['compact_vq_trial']=dict(entries=entries,bundles=groups,scope='Opaque Blue-Eyes and terrain only',runtime='not executed')
    report['texture_bytes']=sum(a['bytes'] for i,a in enumerate(report['textures']) if i not in owners)+sum(g['bytes'] for g in groups)
    report.pop('vq_palette',None)
    write_changed(out/'practice-provenance.json',(json.dumps(report,indent=2)+'\n').encode())
    for row in selected:
        old=json.loads((source/'practice-provenance.json').read_text())['textures'][row['index']]['path']
        p=out/'disc'/old[4:]
        if p.exists():p.unlink() # Candidate-only redundant individual payload.
    print('COMPACT VQ INSTALL',entries,'entries',sum(g['bytes'] for g in groups),'allocated bytes',sum(r['old_bytes'] for r in selected),'previous bytes')

if __name__=='__main__':install(*sys.argv[1:])
