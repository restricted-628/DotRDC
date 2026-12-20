"""Lossless independent ARGB1555 palettes using repeated-color PVR VQ blocks.

Logical W,H uses hardware 2W,2H with point sampling and unchanged normalized
UVs. No quantizer and no global palette bank; fail if more than256 colors.
"""
import struct

def encode(raw):
    words=struct.unpack('<'+'H'*(len(raw)//2),raw)
    colors=sorted(set(words))
    if not 1<=len(colors)<=256:raise ValueError('VQ palette requires1..256 exact colors')
    table={c:i for i,c in enumerate(colors)}
    codebook=b''.join(struct.pack('<4H',c,c,c,c) for c in colors)
    return codebook+bytes(2048-len(codebook))+bytes(table[c] for c in words)

def decode(raw):
    assert len(raw)>2048
    book=struct.unpack('<1024H',raw[:2048])
    assert all(book[4*i:4*i+4]==(book[4*i],)*4 for i in range(256))
    return b''.join(struct.pack('<H',book[4*i]) for i in raw[2048:])
