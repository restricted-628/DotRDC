"""Reproducible accepted compact-VQ profile, prepared entirely offline.

The visually accepted profile is deliberately limited to opaque Blue-Eyes and
neutral terrain. Other textures retain their established lossless packing.
"""
from pathlib import Path
import hashlib,json,struct,subprocess
from build_pvr_assets import write_changed
from pvr_vq_palette import decode as palette_decode
from install_practice_vq_trial import install

def pack(out,sdk):
    out,sdk=Path(out).resolve(),Path(sdk).resolve()
    report=json.loads((out/'practice-provenance.json').read_text())
    if 'compact_vq_trial' in report:
        raise ValueError('compact packing requires the lossless asset-build output')
    work=out/'compact-vq-prepare';work.mkdir(exist_ok=True)
    native=Path(__file__).resolve().parents[1];src=sdk/'utils/pvrtex'
    deps=['vqcompress','elbg','mem','log','bprint','avstring','lfg','crc','md5']
    inputs=[native/'tools/encode_practice_vq.c',*[src/(n+'.c') for n in deps],*sorted(src.rglob('*.h'))]
    fingerprint=hashlib.sha256(b''.join(p.read_bytes() for p in inputs)).hexdigest()
    encoder=work/('encode-'+fingerprint)
    if not encoder.exists():
        subprocess.run(['cc','-std=gnu17','-O2','-Wno-pointer-sign','-DCONFIG_MEMORY_POISONING=0','-DHAVE_FAST_UNALIGNED=0','-I'+str(src),'-I'+str(src/'libavutil'),str(inputs[0]),*[str(src/(n+'.c')) for n in deps],'-lm','-o',str(encoder)],check=True)
    results=[]
    for i,t in enumerate(report['textures']):
        if t['source_model'] not in ('PRM000','PRFIELD'):continue
        assert t['opaque'] and t['format']==1 and t['vq_palette']
        original=(out/'disc'/t['path'][4:]).read_bytes();raw=palette_decode(original)
        digest=hashlib.sha256(raw).hexdigest();assert digest==t['unpacked_sha256']
        rawpath=work/(digest+'.raw');write_changed(rawpath,raw)
        payload=work/(digest+'-'+fingerprint+'-128.vq')
        if not payload.exists():
            subprocess.run([str(encoder),'128',str(rawpath),str(payload)],check=True)
        data=payload.read_bytes();assert len(data)==1024+t['width']*t['height']//4
        assert min(data[1024:])>=128
        assert all(w&0x8000 for w in struct.unpack('<512H',data[:1024]))
        results.append(dict(index=i,model=t['source_model'],entries=128,bytes=len(data),old_bytes=len(original),payload=str(payload),psnr_db=None,source_sha256=digest,sha256=hashlib.sha256(data).hexdigest()))
    assert len(results)==5
    (work/'vq-trials.json').write_text(json.dumps({'results':results},indent=2)+'\n')
    source=work/'lossless-input';(source/'generated').mkdir(parents=True,exist_ok=True)
    write_changed(source/'practice-provenance.json',json.dumps(report).encode())
    write_changed(source/'generated/practice_assets.h',(out/'generated/practice_assets.h').read_bytes())
    install(source,work,out,128)
    final=json.loads((out/'practice-provenance.json').read_text())
    final['compact_vq_profile']={'name':'approved-blue-eyes-terrain-128','entries':128,'encoder_fingerprint':fingerprint,'lossy':True,'preparation':'offline; SDK pvrtex ELBG quality8 seed1','cache_mode_required':False,'source_pixels':[{'index':r['index'],'sha256':r['source_sha256']} for r in results]}
    write_changed(out/'practice-provenance.json',(json.dumps(final,indent=2)+'\n').encode())

if __name__=='__main__':
    import sys
    pack(*sys.argv[1:])
