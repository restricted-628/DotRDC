/* Offline adapter to the fork's pvrtex ELBG compressor. Input consists of
 * twiddled ARGB1555 words: every four consecutive words form one VQ vector.
 * This first trial admits opaque textures only, preserving alpha exactly. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "vqcompress.h"

int main(int argc,char **argv) {
    assert(argc==4);
    unsigned entries=(unsigned)strtoul(argv[1],NULL,10);
    assert(entries==64||entries==128||entries==256);
    FILE *f=fopen(argv[2],"rb");assert(f);
    assert(!fseek(f,0,SEEK_END));long bytes=ftell(f);assert(bytes>0&&bytes%8==0);
    rewind(f);uint8_t *raw=malloc(bytes),*rgb=malloc(bytes/2*3);assert(raw&&rgb);
    assert(fread(raw,1,bytes,f)==(size_t)bytes&&fgetc(f)==EOF);fclose(f);
    for(long i=0;i<bytes/2;++i) {
        unsigned v=raw[2*i]|((unsigned)raw[2*i+1]<<8);assert(v&0x8000);
        rgb[3*i]=((v>>10)&31)*255/31;
        rgb[3*i+1]=((v>>5)&31)*255/31;rgb[3*i+2]=(v&31)*255/31;
    }
    VQCompressor c;vqcInit(&c,VQC_UINT8,3,4,entries);
    vqcAddPoints(&c,rgb,bytes/2);vqcResults r=vqcCompress(&c,8);
    assert(r.codebook&&r.indices);uint8_t *book=r.codebook;
    f=fopen(argv[3],"wb");assert(f);
    for(unsigned i=0;i<entries*4;++i) {
        unsigned rr=(book[3*i]*31+127)/255,gg=(book[3*i+1]*31+127)/255;
        unsigned bb=(book[3*i+2]*31+127)/255,v=0x8000|(rr<<10)|(gg<<5)|bb;
        assert(fputc(v&255,f)!=EOF&&fputc(v>>8,f)!=EOF);
    }
    for(long i=0;i<bytes/8;++i) {
        assert(r.indices[i]>=0&&(unsigned)r.indices[i]<entries);
        assert(fputc(r.indices[i]+256-entries,f)!=EOF);
    }
    assert(!fclose(f));free(r.codebook);free(r.indices);free(raw);free(rgb);
    return 0;
}
