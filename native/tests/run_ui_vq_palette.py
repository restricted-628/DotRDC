#!/usr/bin/env python3
"""Encoded UI payloads against actual KOS VQ palette and layout helpers."""
from math_provider import host_math_flags
from pathlib import Path
import json,subprocess,sys
sdk,out=map(lambda s:Path(s).resolve(),sys.argv[1:]);native=Path(__file__).resolve().parents[1]
assets=json.loads((out/'duel-ui-provenance.json').read_text())['assets']
assets+=json.loads((out/'practice-provenance.json').read_text())['textures']
assets+=[dict(a,width=128,height=128) for a in json.loads((out/'tutorial-text-provenance.json').read_text())['pictures']]
specs=','.join('{"'+str(out/'disc'/a['path'][4:])+'",'+','.join(str(a[k]) for k in ('width','height','bytes'))+'}' for a in assets if a.get('vq_palette'))
c='''#include <dc/pvr.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
static const struct {const char *path;unsigned w,h,bytes;} assets[]={'''+specs+'''};
int main(void) {
 for(unsigned i=0;i<sizeof(assets)/sizeof(*assets);++i) {
  pvr_txr_surface_t s;assert(!pvr_txr_surface_init(&s,assets[i].w*2,assets[i].h*2,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_VQ,false));
  assert(s.byte_size==assets[i].bytes&&s.codebook_size==2048);
  pvr_txr_level_info_t level;assert(!pvr_txr_surface_get_level(&s,0,&level));
  assert(level.offset==2048&&level.byte_size==assets[i].w*assets[i].h);
  FILE *f=fopen(assets[i].path,"rb");assert(f);unsigned char *data=malloc(s.byte_size);assert(data);
  assert(fread(data,1,s.byte_size,f)==s.byte_size&&fgetc(f)==EOF);fclose(f);
  uint16_t colors[256];for(unsigned n=0;n<256;++n)colors[n]=data[8*n]|(data[8*n+1]<<8);
  unsigned char book[2048];assert(!pvr_txr_vq_palette_build(book,sizeof(book),colors,256));
  assert(!memcmp(book,data,2048));free(data);
 }
 printf("VQ SDK PASS assets=%zu actual_layout=1 actual_codebook_helper=1 independent_palettes=1 logical_dimensions_doubled=1 GPU=0\\n",sizeof(assets)/sizeof(*assets));
}
'''
p=out/'ui-vq-sdk.c';p.write_text(c)
subprocess.run(['cc',*host_math_flags(),'-std=c17','-O1','-g','-fsanitize=address,undefined','-I'+str(sdk/'utils/pvr-texture-layout-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),str(p),str(sdk/'kernel/arch/dreamcast/hardware/pvr/pvr_texture_layout.c'),'-o',str(out/'ui-vq-sdk')],check=True)
subprocess.run([str(out/'ui-vq-sdk')],check=True)
