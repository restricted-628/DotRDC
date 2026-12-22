"""Compare stereo Flycast SDL output with independent US PCM windows (not a perf test)."""
import argparse
from pathlib import Path
import sys
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from disc_map import Iso


def verify(iso, capture, ident, gain=False):
    with iso.open("rb") as f:
        d=Iso(f)
        path=f"SOUND/BGM/{ident%1000//10:02d}/{ident:04d}.PCM"
        src=np.frombuffer(d.read(*d.find(path)),dtype="<i2",offset=2048)
    src=src[:(len(src)//2)*2].reshape(-1,2)
    out=np.fromfile(capture,dtype="<i2").reshape(-1,2).astype(float)
    step=557/1024  # 24 kHz expressed by the AICA octave/fine step
    taps=4096; fft=1<<(len(out)+taps-1).bit_length()
    squares=np.vstack([np.zeros(2),np.cumsum(out*out,axis=0)])
    norm=np.sqrt(np.maximum(1,squares[taps:]-squares[:-taps]))
    spectrum=np.fft.rfft(out,fft,axis=0)
    positions=[]
    for start in (12000,36000,60000):
        at=start+np.arange(taps)*step
        i=at.astype(int); frac=(at-i)[:,None]
        sig=src[i]*(1-frac)+src[i+1]*frac
        sig-=sig.mean(axis=0)
        corr=np.fft.irfft(spectrum*np.fft.rfft(sig[::-1],fft,axis=0),fft,axis=0)
        corr=corr[taps-1:len(out)]/(norm*np.sqrt(np.sum(sig*sig,axis=0)))
        ix=corr.argmax(axis=0); best=corr[ix,[0,1]]
        print(f"source {start}: output {ix.tolist()}, correlations {best.tolist()}")
        if min(best)<.97 or abs(int(ix[0])-int(ix[1]))>2: raise ValueError("stereo source mismatch")
        positions.append(int(ix[0]))
    if any(abs((b-a)*step-24000)>4 for a,b in zip(positions,positions[1:])):
        raise ValueError("captured timeline does not match the two source intervals")
    if gain:
        # Same clock/phase throughout; never align a new peak after muting.
        for frame,low,high in ((86000,.9,1.1),(105000,0,0),(130000,.9,1.1),
                               (165000,.3,.8)):
            ix=positions[0]+round((frame-12000)/step)
            observed=out[ix:ix+1024]
            if len(observed)!=1024: raise ValueError("missing gain window")
            at=12000+(ix-positions[0]+np.arange(1024))*step
            j=at.astype(int); frac=(at-j)[:,None]
            ref=src[j]*(1-frac)+src[j+1]*frac
            if np.min(np.mean(ref**2,axis=0))<10000: raise ValueError("quiet reference")
            scale=(ref*observed).sum(axis=0)/(ref*ref).sum(axis=0)
            print(f"gain source {frame}: {scale.tolist()}")
            if high==0:
                if observed.any(): raise ValueError("muted source still audible")
            else:
                corr=(ref*observed).sum(axis=0)/np.sqrt((ref*ref).sum(axis=0)*
                                                         np.maximum(1,(observed*observed).sum(axis=0)))
                if min(corr)<.96 or min(scale)<low or max(scale)>high:
                    raise ValueError("wrong gain or source position")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("iso",type=Path);p.add_argument("capture",type=Path)
    p.add_argument("--id",type=int,default=2,choices=(2,2008))
    p.add_argument("--gain",action="store_true",help="also verify the source-level and fade fixture")
    a=p.parse_args();verify(a.iso,a.capture,a.id,a.gain)
