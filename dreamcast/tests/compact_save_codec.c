/* Host test. Build with the fork's vmu_pkg_codec.c and dc/vmu_pkg.h. */
#include "dreamcast/save.h"
#include <dc/vmu_pkg.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Independent bitwise CRC for the host package codec's platform dependency. */
uint16_t net_crc16ccitt(const uint8_t *p,int n,uint16_t crc) {
    while(n--) {
        crc^=(uint16_t)*p++<<8;
        for(int i=0;i<8;i++) crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    }
    return crc;
}
static uint8_t src[DOTR_SAVE_BYTES], decoded[DOTR_SAVE_BYTES], wire[DOTR_SAVE_MAX+2];
static uint32_t rng=1977;
static uint32_t next(void) { rng=rng*1664525u+1013904223u;return rng; }
static size_t roundtrip(void) {
    uint8_t *payload=wire+1;
    size_t n=dotr_save_encode(src,NULL,0);
    assert(n>5 && n<=DOTR_SAVE_MAX);
    memset(wire,0x44,sizeof(wire));
    assert(!dotr_save_encode(src,payload,n-1));
    for(size_t i=0;i<sizeof(wire);i++) assert(wire[i]==0x44);
    assert(dotr_save_encode(src,payload,n)==n && wire[0]==0x44 && wire[n+1]==0x44);
    assert(dotr_save_decode(payload,n,decoded) && !memcmp(src,decoded,sizeof(src)));
    assert(!dotr_save_decode(payload,n-1,decoded) && !dotr_save_decode(payload,n+1,decoded));
    vmu_pkg_t pkg={0},parsed;
    uint8_t *file; int bytes;
    strcpy(pkg.app_id,"DotRDC");pkg.data=payload;pkg.data_len=(int)n;
    assert(!vmu_pkg_build(&pkg,&file,&bytes) && (size_t)bytes==128+n);
    assert(!vmu_pkg_parse(file,bytes,&parsed) && !strcmp(parsed.app_id,pkg.app_id));
    assert(dotr_save_decode(parsed.data,parsed.data_len,decoded) && !memcmp(src,decoded,sizeof(src)));
    file[bytes-1]^=1;
    assert(vmu_pkg_parse(file,bytes,&parsed)<0);
    free(file);
    return n;
}
int main(void) {
    /* An all-implicit record, then mutations to arbitrary original fields. */
    const uint8_t empty[]={ 'D','R','S','1',0,0x3c,0x40 };
    assert(dotr_save_decode(empty,sizeof(empty),src));
    assert(roundtrip()==7);
    src[0]=1;src[2]=0x79;assert(roundtrip()==13);
    for(unsigned i=0;i<100;i++) {
        for(unsigned j=0;j<33;j++) src[next()%sizeof(src)]=(uint8_t)(next()>>24);
        roundtrip();
    }
    for(unsigned i=0;i<sizeof(src);i++) src[i]=(uint8_t)(next()>>24);
    assert(roundtrip()==DOTR_SAVE_MAX && wire[5]==1);
    uint8_t malformed[sizeof(empty)];
    for(int i=0;i<4;i++) {
        memcpy(malformed,empty,sizeof(empty));
        if(i==0) malformed[0]='?';
        if(i==1) malformed[4]=2;
        if(i==2) malformed[5]=malformed[6]=0;
        if(i==3) malformed[5]++;
        assert(!dotr_save_decode(malformed,sizeof(empty),decoded));
    }
    puts("Compact save + VMS round trips, dense fallback, bounds and damaged packages passed.");
}
