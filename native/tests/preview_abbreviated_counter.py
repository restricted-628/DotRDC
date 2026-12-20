#!/usr/bin/env python3
"""Capture the native counter's quads and preview its PVR blend model.
No GPU/emulator invocation. Quantization is bounded against an expanded-RGBA
integer source blend model; that is not a PS2 framebuffer pixel-parity claim.
"""
from math_provider import host_math_flags
import argparse
import json
import re
import struct
import subprocess
import sys
from pathlib import Path
from PIL import Image

p = argparse.ArgumentParser()
p.add_argument('out', type=Path)
a = p.parse_args()
out = a.out.resolve()
native = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(native/'tools'))
from build_pvr_assets import spread
source = (native/'src/renderer/abbreviated_video.inc').read_text()
draw = source[source.index('static void abbreviated_draw_counter'):]
code = r'''
#include "abbreviated_counter.h"
#include <stdio.h>
#include <stdlib.h>
typedef struct {unsigned id;} pvr_poly_hdr_t;
static pvr_poly_hdr_t abbreviated_counter_header={1},abbreviated_counter_additive_header={2};
static void quad(const pvr_poly_hdr_t *h,float x,float y,float w,float height,
                 float u0,float v0,float u1,float v1,uint32_t color) {
    printf("[%u,%.8f,%.8f,%.8f,%.8f,%.8f,%.8f,%.8f,%.8f,%u]\n",
           h->id,x,y,w,height,u0,v0,u1,v1,color);
}
'''+draw+r'''
int main(int argc,char **argv) {
    assert(argc==2);unsigned alpha=atoi(argv[1]);
    if(alpha==999) {
        for(unsigned i=0;i<=128;++i) {
            uint32_t colors[2]={0};unsigned n=abbreviated_counter_colors(i,colors);
            printf("[%u,%u,%u]\n",n,colors[0],colors[1]);
        }
    } else {
        abbreviated_draw_counter(-350,470,alpha);
        abbreviated_draw_counter(-1400,170,alpha);
    }
}
'''
test = out/'counter-pvr-capture.c'
test.write_text(code)
exe = out/'counter-pvr-capture'
subprocess.run(['cc',*host_math_flags(), '-std=gnu17', '-O2', '-Wall', '-Wextra', '-Werror', '-g',
                '-fsanitize=address,undefined', '-I'+str(native/'include'), str(test), '-o', str(exe)], check=True)
prepared = out/'prepared-battle'
palette_first=json.loads((prepared/'provenance.json').read_text())['first_palette_index']
palette = struct.unpack('<33I', (prepared/'C604FX.PAL').read_bytes())
tex = (prepared/'C604LP.PVR').read_bytes()
assert len(tex) == 4096
colors = [json.loads(line) for line in subprocess.check_output([str(exe), '999'], text=True).splitlines()]
peak_error = 0
for alpha, (passes, first, extra) in enumerate(colors):
    assert passes <= 2 and (passes == 0) == (alpha == 0)
    for texel in palette:
        assert texel >> 24 in (0, 255)
        for shift, source_channel in ((16, 176), (8, 80), (0, 96)):
            tex_channel = (texel >> shift)&255
            reference = min(255, ((tex_channel*source_channel)//128)*alpha//128)
            actual = min(255, tex_channel*((first >> shift)&255)//255 +
                         (tex_channel*((extra >> shift)&255)//255 if passes == 2 else 0)) if passes else 0
            peak_error = max(peak_error, abs(reference-actual))
assert peak_error <= 2, peak_error

for alpha in (128, 64, 8, 0):
    quads = [json.loads(line) for line in subprocess.check_output([str(exe), str(alpha)], text=True).splitlines()]
    assert len(quads) <= 18
    image = Image.new('RGB', (640, 480))
    pixels = image.load()
    for y in range(480):
        for x in range(640):
            pixels[x,y] = (28,40,60) if ((x//16+y//16)&1) else (48,60,80)
    untouched = image.copy()
    import math
    for mode,x,y,w,h,u0,v0,u1,v1,color in quads:
        for yy in range(max(0,math.ceil(y-.5)), min(480,math.ceil(y+h-.5))):
            for xx in range(max(0,math.ceil(x-.5)), min(640,math.ceil(x+w-.5))):
                u = int((u0+(xx+.5-x)*(u1-u0)/w)*16)
                v = int((v0+(yy+.5-y)*(v1-v0)/h)*256)
                rgba = palette[tex[(v//16)*256+spread(v%16)+(spread(u)<<1)]-palette_first]
                if rgba >> 24 == 0:
                    continue
                rgb = [((rgba>>k)&255)*((color>>k)&255)//255 for k in (16,8,0)]
                pixels[xx,yy] = tuple(min(255,c+pixels[xx,yy][i]) if mode == 2 else c for i,c in enumerate(rgb))
    if not alpha:
        assert image.tobytes() == untouched.tobytes()
    image.save(out/f'abbreviated-counter-alpha-{alpha}.png')
    (out/f'abbreviated-counter-alpha-{alpha}.json').write_text(json.dumps(quads)+'\n')
print(f'ABBREVIATED COUNTER PVR MODEL PASS alphas=129 palette_colors=33 max_rgb_error={peak_error} peak_quads=18 extra_textures=0 gpu=0')
