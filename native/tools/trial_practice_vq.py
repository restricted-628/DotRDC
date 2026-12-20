"""Build opaque Blue-Eyes/terrain VQ trials with the fork's own ELBG encoder.

No source asset is modified. Produces compact payloads and quantitative error
against the lossless prepared pixels; renderer comparisons remain separate.
"""
from pathlib import Path
import hashlib,json,math,struct,subprocess,sys
import numpy as np
from pvr_vq_palette import decode as palette_decode

def decode(payload, entries, texels):
    if not 1 <= entries <= 256 or texels % 4:
        raise ValueError('invalid VQ dimensions/codebook')
    if len(payload) != entries*8+texels//4:
        raise ValueError('invalid VQ payload size')
    book=np.frombuffer(payload[:entries*8],dtype='<u2').reshape(entries,4)
    indices=np.frombuffer(payload[entries*8:],dtype=np.uint8).astype(np.int32)-(256-entries)
    if np.any(indices<0) or np.any(indices>=entries):
        raise ValueError('index addresses absent compact codebook entry')
    return book[indices].astype('<u2').tobytes()

def rgb(raw):
    w=np.frombuffer(raw,dtype='<u2').astype(np.uint32)
    return np.stack(((w>>10)&31,(w>>5)&31,w&31),axis=-1).astype(np.float64)*255/31

def main(sdk,source,out):
    sdk,source,out=map(lambda p:Path(p).resolve(),(sdk,source,out));out.mkdir(exist_ok=True)
    native=Path(__file__).resolve().parents[1];src=sdk/'utils/pvrtex'
    encoder=out/'encode-vq'
    deps=['vqcompress','elbg','mem','log','bprint','avstring','lfg','crc','md5']
    command=['cc','-std=gnu17','-O2','-Wno-pointer-sign','-DCONFIG_MEMORY_POISONING=0','-DHAVE_FAST_UNALIGNED=0','-I'+str(src),'-I'+str(src/'libavutil'),str(native/'tools/encode_practice_vq.c'),*[str(src/(n+'.c')) for n in deps],'-lm','-o',str(encoder)]
    subprocess.run(command,check=True)
    manifest=json.loads((source/'practice-provenance.json').read_text());results=[]
    for i,t in enumerate(manifest['textures']):
        if t['source_model'] not in ('PRM000','PRFIELD'):continue
        assert t['opaque'] and t['format']==1 and t['vq_palette']
        original=(source/'disc'/t['path'][4:]).read_bytes();raw=palette_decode(original)
        assert hashlib.sha256(raw).hexdigest()==t['unpacked_sha256']
        rawpath=out/f'texture-{i}-original.bin';rawpath.write_bytes(raw)
        for entries in (64,128,256):
            path=out/f'texture-{i}-{entries}.vq'
            subprocess.run([str(encoder),str(entries),str(rawpath),str(path)],check=True)
            payload=path.read_bytes();decoded=decode(payload,entries,t['width']*t['height'])
            assert all(v&0x8000 for v in struct.unpack('<'+'H'*(len(decoded)//2),decoded))
            error=rgb(decoded)-rgb(raw);mse=float(np.mean(error**2))
            results.append(dict(index=i,model=t['source_model'],width=t['width'],height=t['height'],entries=entries,bytes=len(payload),old_bytes=len(original),psnr_db=10*math.log10(255**2/mse) if mse else None,mean_absolute_rgb_error=float(np.mean(abs(error))),max_rgb_error=float(abs(error).max()),payload=str(path),sha256=hashlib.sha256(payload).hexdigest(),source_sha256=hashlib.sha256(raw).hexdigest()))
            print(f'VQ trial texture={i} entries={entries} bytes={len(payload)} PSNR={results[-1]["psnr_db"]:.2f}',flush=True)
    report=dict(encoder='Existing SDK pvrtex ELBG, quality8 fixed seed1, opaque RGB1555',sdk_sources={str((src/(n+'.c')).relative_to(sdk)):hashlib.sha256((src/(n+'.c')).read_bytes()).hexdigest() for n in deps},results=results,limits=['Lossy offline encoding; PSNR does not replace visual inspection','No Flycast or hardware execution; payload bytes exclude sector padding'])
    (out/'vq-trials.json').write_text(json.dumps(report,indent=2)+'\n')

if __name__=='__main__':main(*sys.argv[1:])
