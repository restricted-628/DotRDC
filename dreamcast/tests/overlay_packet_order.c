/* Selected SH-4 packet order control. Run with --order-only. A separate
 * insertion oracle checks byte ordering, not merely triangle counts. */
#include "effect_quad_order.h"
#include "effect_packet_move.h"

enum { MAX = 704, CAP = MAX * 160 };
static _Alignas(32) unsigned char arena[CAP + 64];
static _Alignas(32) pvr_poly_hdr_t headers[3];
static const pvr_poly_hdr_t *const table[]={headers,headers+1,headers+2};
static uint16_t keys[MAX], order[MAX], expected[MAX];
static uint8_t kinds[MAX], sorted[MAX];
volatile unsigned cases, failures, bad_line, digest, active_case;
#define CHECK(x) do { ++cases; if(!(x)) { ++failures; if(!bad_line) bad_line=__LINE__; } } while(0)

__attribute__((noinline)) int packet_result(void) {
    return failures;
}

static void seed(unsigned n,unsigned pattern,int external) {
    orbit_quad_t *q=(void *)(arena+32);
    unsigned r=42;
    for(unsigned i=0;i<n;++i) {
        r=r*1664525u+1013904223u;
        keys[i]=pattern==0 ? 17 : pattern==1 ? i/4 : pattern==2 ? n-i :
                pattern==3 ? (r>>24)%17 : pattern==4 ? (r>>20) : (n-i)/3;
        kinds[i]=pattern==0 ? 1 : pattern==4 ? i%3 : (i/5)%3;
        for(unsigned j=0;j<4;++j)
            q[i].v[j]=(pvr_vertex_t){ .flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=(float)i,.y=1+j,.z=1,.argb=0xff000000u+4*i+j };
        if(external!=1) {
            q[i].v[0].oargb=keys[i];
            q[i].v[1].oargb=kinds[i];
        }
    }
}
static int finish(dotr_field_packet_buffer_t *span,unsigned n,int external) {
    if(external>=2) {
        orbit_quad_t *q=(void *)(arena+32);
        unsigned prefix=external==2 ? n : n/2;
        for(unsigned i=0;i<prefix;++i) q[i].v[3].oargb=prefix-1-i;
        return effect_quad_finish_indexed(span,q,n,table,prefix);
    }
    if(external) return dotr_effect_finish_quads(span,keys,kinds,n,table,order,sorted);
    return effect_quad_finish(span,arena+32,n,table);
}
static void verify(unsigned n,unsigned pattern,int external) {
    seed(n,pattern,external);
    unsigned prefix=external==2 ? n : external==3 ? n/2 : 0;
    for(unsigned i=0;i<n;++i) {
        unsigned src=i<prefix ? prefix-1-i : i;
        unsigned j=i;
        while(j && keys[expected[j-1]]<=keys[src]) {
            expected[j]=expected[j-1];
            --j;
        }
        expected[j]=src;
    }
    if(!external) {
        /* Exercise the same depth and tie patterns with complete sprites. */
        uint32_t *words=(void *)(arena+32);
        for(unsigned i=0;i<n*24;++i) words[i]=i;
        memset(arena,0xac,32);
        memset(arena+32+n*96,0xac,32);
        dotr_effect_order(keys,n,order);
        dotr_effect_permute_sprites(arena+32,order,n);
        for(unsigned i=0;i<n;++i) {
            CHECK(order[i]==i);
            for(unsigned k=0;k<24;++k)
                CHECK(words[24*i+k]==24*expected[i]+k);
        }
        for(unsigned i=0;i<32;++i) CHECK(arena[i]==0xac && arena[32+n*96+i]==0xac);
        seed(n,pattern,external);
    }
    size_t size=32+n*128;
    for(unsigned i=0;i<n;++i)
        if(!i || kinds[expected[i]]!=kinds[expected[i-1]]) size+=32;
    if(n) {
        dotr_field_packet_buffer_t small={arena,size-1,32};
        CHECK(finish(&small,n,external)==-ENOSPC && small.bytes==32);
        seed(n,pattern,external);
    }
    memset(arena,0xac,32);
    memset(arena+size,0xac,32);
    dotr_field_packet_buffer_t out={arena,size,32};
    CHECK(!finish(&out,n,external) && out.bytes==size);
    unsigned off=32;
    for(unsigned i=0;i<n;++i) {
        unsigned id=expected[i];
        if(!i || kinds[id]!=kinds[expected[i-1]]) {
            CHECK(!memcmp(arena+off,table[kinds[id]],32));
            off+=32;
        }
        pvr_vertex_t *v=(void *)(arena+off);
        for(unsigned j=0;j<4;++j) {
            pvr_vertex_t ref={.flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=(float)id,.y=1+j,.z=1,.argb=0xff000000u+4*id+j};
            CHECK(!memcmp(&ref,v+j,32));
        }
        off+=128;
    }
    for(unsigned i=0;i<32;++i) CHECK(arena[i]==0xac && arena[size+i]==0xac);
}
int main(void) {
    for(unsigned i=0;i<3;++i) memset(headers+i,0x81+i,32);
    if(active_case) {
        unsigned mode=(active_case-1)/6, pattern=(active_case-1)%6;
        seed(MAX,pattern,mode);
        dotr_field_packet_buffer_t out={arena,sizeof arena,32};
        CHECK(!finish(&out,MAX,mode));
        unsigned hash=0;
        for(unsigned i=32;i<out.bytes;i+=32)
            hash=hash*33u+((pvr_vertex_t *)(arena+i))->argb;
        digest=hash;
    } else {
        _Alignas(32) uint8_t block[512],reference[512];
        for(unsigned i=0;i<4;++i) for(unsigned j=0;j<4;++j)
            for(unsigned n=0;n<=12;++n) {
                for(unsigned k=0;k<512;++k) block[k]=reference[k]=(k*13u+k/16);
                memmove(reference+32*i,reference+32*j,n*32);
                dotr_packet_move(block+32*i,block+32*j,n*32);
                CHECK(!memcmp(block,reference,sizeof block));
            }
        const unsigned counts[]={0,1,2,3,11,32,37,127,MAX};
        for(unsigned mode=0;mode<4;++mode)
            for(unsigned p=0;p<6;++p)
                for(unsigned i=0;i<sizeof counts/sizeof *counts;++i)
                    verify(counts[i],p,mode);
    }
    return packet_result();
}
