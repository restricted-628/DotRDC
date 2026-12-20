"""Check trial bundles with actual SDK layout/reservation code and renderer release.

ASan/UBSan host assertions do not establish GPU sampling or real DMA behavior.
"""
from math_provider import host_math_flags
from pathlib import Path
import json,subprocess,sys,zlib
sdk,out=(Path(p).resolve() for p in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
j=json.loads((out/'practice-provenance.json').read_text());groups=j['compact_vq_trial']['bundles']
for g in groups:
    b=(out/'disc'/g['path'][4:]).read_bytes();assert len(b)==g['bytes'] and not len(b)%2048 and zlib.crc32(b)==g['crc']
    intervals=[]
    for i in g['members']:
        t=j['textures'][i];start=t['bundle_offset'];end=start+t['bytes'];assert start%32==0 and end<=g['payload_bytes']
        p=b[start:end];assert zlib.crc32(p)==t['crc']
        assert len(p)==8*t['vq_entries']+t['width']*t['height']//4
        assert min(p[8*t['vq_entries']:])>=256-t['vq_entries']
        intervals.append((start,end))
    assert all(a[1]<=b[0] for a,b in zip(sorted(intervals),sorted(intervals)[1:]))
    assert not any(b[g['payload_bytes']:])
source=(native/'src/renderer/practice_video.inc').read_text()
release=source[source.index('static void practice_textures_release_unused('):source.index('static void practice_renderer_release(')]
c=r'''#include <dc/pvr.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include "practice_assets.h"
/* The reservation-test shim predates this declaration; implementation below
 * is still the actual SDK layout source, with its public signature. */
int pvr_txr_surface_get_vq_index_base(const pvr_txr_surface_t *surface);
static pvr_txr_surface_t practice_surfaces[PRACTICE_TEXTURE_COUNT];
static pvr_mem_reservation_t practice_reservations[PRACTICE_TEXTURE_COUNT];
static bool practice_texture_live[PRACTICE_TEXTURE_COUNT];
static uintptr_t next_address=PVR_RAM_INT_BASE+0x1000u;
static unsigned allocations,frees;
pvr_ptr_t pvr_mem_malloc(size_t size) {
 pvr_ptr_t p=(pvr_ptr_t)next_address;next_address+=size;assert(!(next_address&31));++allocations;return p;
}
void pvr_mem_free(pvr_ptr_t pointer) {
 bool found=false;
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(practice_reservations[i].base==pointer) {
  found=true;uintptr_t start=(uintptr_t)pointer,end=start+practice_reservations[i].capacity;
  for(unsigned j=0;j<PRACTICE_TEXTURE_COUNT;++j) {
   uintptr_t p=(uintptr_t)practice_surfaces[j].vram;
   assert(!p||p<start||p>=end); /* All sibling views retired before free. */
  }
 }
 assert(found);++frees;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {assert(!s->owns_vram);memset(s,0,sizeof(*s));}
static void release_surfaces(const char *name,pvr_txr_surface_t *s,unsigned count,pvr_mem_reservation_t *r) {
 (void)name;assert(!count&&!s);pvr_mem_reservation_release(r);
}
''' + release + r'''
int main(int argc,char **argv) {
 assert(argc==2);unsigned checked=0;bool needed[PRACTICE_TEXTURE_COUNT]={0};
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(practice_vq_entries[i]) {
  const practice_texture_t *a=&practice_textures[i];unsigned owner=practice_vq_owner[i]-1;
  const __typeof__(practice_vq_bundles[0]) *b=&practice_vq_bundles[owner];
  pvr_mem_reservation_t *r=&practice_reservations[owner];
  if(!r->capacity)assert(!pvr_mem_reservation_alloc(r,b->bytes));
  pvr_txr_surface_t *s=&practice_surfaces[i];
  assert(!pvr_txr_surface_init_vq(s,a->width,a->height,PVR_TXR_SURFACE_ARGB1555,practice_vq_entries[i],false));
  assert(s->byte_size==a->bytes);
  assert(!pvr_txr_surface_bind_reservation(s,r,practice_vq_offset[i]));
  pvr_ptr_t header,dma;assert(!pvr_txr_surface_get_texture_address(s,&header));
  assert(!pvr_mem_reservation_get(r,0,b->bytes,32,&dma));assert(dma==r->base);
  assert((uintptr_t)header+2048==(uintptr_t)s->vram+s->codebook_size);
  assert(pvr_txr_surface_get_vq_index_base(s)==256-(int)practice_vq_entries[i]);
  char path[2048];snprintf(path,sizeof(path),"%s%s",argv[1],b->path+3);
  FILE *f=fopen(path,"rb");assert(f);uint8_t *data=malloc(b->bytes);assert(data);
  assert(fread(data,1,b->bytes,f)==b->bytes&&fgetc(f)==EOF);fclose(f);
  for(size_t n=0;n<s->data_size;++n) {
   unsigned index=data[practice_vq_offset[i]+s->codebook_size+n];
   uintptr_t address=(uintptr_t)header+index*8;
   assert(address>=(uintptr_t)s->vram&&address+8<=(uintptr_t)s->vram+s->codebook_size);
  }
  free(data);practice_texture_live[i]=true;needed[i]=owner==11;++checked;
 }
 assert(checked==5&&allocations==2);
 practice_textures_release_unused(needed);assert(frees==1);
 assert(practice_texture_live[11]&&practice_surfaces[11].vram);
 practice_textures_release_unused(needed);assert(frees==1);
 /* Full cleanup also clears bound views whose load was never published. */
 practice_texture_live[11]=false;practice_textures_release_unused(NULL);assert(frees==2);
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)assert(!practice_surfaces[i].vram&&!practice_reservations[i].capacity);
 practice_textures_release_unused(NULL);assert(frees==2);
 puts("COMPACT VQ SDK PASS textures=5 bundles=2 indices_in_stored_codebooks=1 DMA_uses_reservation_base=1 shared_views_retire_before_free=1 partial_setup_cleanup=1 GPU=0");
}
'''
p=out/'compact-vq-sdk.c';p.write_text(c);hw=sdk/'kernel/arch/dreamcast/hardware/pvr'
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(sdk/'utils/pvr-reservation-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-I'+str(out/'generated'),str(p),*[str(hw/(name+'.c')) for name in ('pvr_texture_layout','pvr_texture_reservation','pvr_mem_reservation')],'-o',str(out/'compact-vq-sdk')],check=True)
subprocess.run([str(out/'compact-vq-sdk'),str(out/'disc')],check=True)
