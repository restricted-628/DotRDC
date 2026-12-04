/* Host: first traversal and actual decoder rewind (or validated footer)
 * for each indexed retail song, against the independent little-endian table. */
#include <kosdec/acx.h>
#include <kosdec/adx_stream.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned le32(const unsigned char *p) {
    return p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;
}
static ptrdiff_t input(void *ctx,uint64_t pos,void *dst,size_t n) {
    FILE *f=ctx;
    return fseek(f,(long)pos,SEEK_SET) || ferror(f) ? -1 : (ptrdiff_t)fread(dst,1,n,f);
}
static struct kosdec_adx_input_result member(void *m,uint32_t pos,uint8_t *dst,size_t n) {
    size_t used;
    enum kosdec_acx_status s=kosdec_acx_read(m,pos,dst,n,&used);
    return (struct kosdec_adx_input_result){s==KOSDEC_ACX_OK ? KOSDEC_ADX_INPUT_DATA :
           s==KOSDEC_ACX_EOF ? KOSDEC_ADX_INPUT_END : KOSDEC_ADX_INPUT_ERROR,used};
}
static int track(FILE *f,unsigned bytes,unsigned id,unsigned frames,unsigned start,unsigned end) {
    struct kosdec_acx archive;
    struct kosdec_acx_member m;
    struct kosdec_adx_info info;
    uint8_t h[64];size_t n;
    unsigned prefix=(-start)%32;
    if(kosdec_acx_open(&archive,input,f,bytes)!=KOSDEC_ACX_OK ||
       kosdec_acx_get(&archive,id/1000,&m)!=KOSDEC_ACX_OK ||
       kosdec_acx_read(&m,0,h,sizeof h,&n)!=KOSDEC_ACX_OK ||
       kosdec_adx_probe_header(h,n,&info)!=KOSDEC_ADX_DONE ||
       info.channels!=2 || info.sample_rate!=24000 || info.total_frames!=frames+prefix ||
       info.inserted_frames!=prefix || info.loop.present!=(end!=0) ||
       (end && (info.loop.start_frame!=start+prefix || info.loop.end_frame!=end+prefix))) return 0;
    struct kosdec_adx_stream stream;
    kosdec_adx_stream_init(&stream,member,&m,m.bytes,end!=0);
    int16_t pcm[64]; unsigned got=0;
    for(unsigned calls=0;calls<4*frames+32;calls++) {
        unsigned capacity=got<prefix ? prefix-got : 32;
        struct kosdec_adx_stream_result r=kosdec_adx_stream_read(&stream,pcm,capacity);
        if(stream.wraps) return stream.wraps==1 && end && got==end+prefix &&
                              stream.source_frame==start+prefix+r.frames;
        got+=r.frames;
        if(r.status==KOSDEC_ADX_DONE) return !end && got==frames+prefix;
        if(r.status!=KOSDEC_ADX_MORE || got>frames+prefix) return 0;
    }
    return 0;
}
int main(int argc,char **argv) {
    if(argc!=3) return 2;
    FILE *f=fopen(argv[1],"rb");unsigned char table[4096];
    if(!f || fread(table,1,sizeof table,f)!=sizeof table || fgetc(f)!=EOF) return 1;
    fclose(f);
    unsigned count=0,finite=0,shifted=0;
    for(unsigned i=0;i<256;i++) {
        unsigned char *r=table+16*i;
        unsigned size=le32(r), id=le32(r+4), start=le32(r+8), end=le32(r+12);
        if(!size) continue;
        char path[1024];
        int n=snprintf(path,sizeof path,"%s/F%04u.ACX",argv[2],id%1000);
        if(n<0 || (size_t)n>=sizeof path || !(f=fopen(path,"rb")) || fseek(f,0,SEEK_END)) return 1;
        long extent=ftell(f);
        if(extent<=0 || extent>UINT32_MAX || !track(f,(unsigned)extent,id,size/4,start,end)) {
            fprintf(stderr,"failed retail ID %u\n",id);return 1;
        }
        fclose(f);count++;finite+=!end;shifted+=!!(start%32);
    }
    printf("decoded %u, rewound %u, finite %u, prefix-trimmed %u\n",count,count-finite,finite,shifted);
    return count!=62 || finite!=3 || shifted!=31;
}
