"""Lossless palette encoding of already-quantized ARGB1555 PVR texels."""
import struct

def encode(twiddled):
    words=struct.unpack('<'+'H'*(len(twiddled)//2),twiddled)
    colors=sorted(set(words));assert len(colors)<=256
    lookup={c:i for i,c in enumerate(colors)}
    payload=bytes(lookup[c] for c in words)
    assert all(colors[i]==c for i,c in zip(payload,words))
    palette=[((255 if c&32768 else 0)<<24)|(((c>>10)&31)*255//31<<16)|(((c>>5)&31)*255//31<<8)|((c&31)*255//31) for c in colors]
    return payload,palette+[0]*(256-len(palette))
