/* Host regression: use libACX's real read contract and libADX's real parser. */
#include "../platform/bgm_member.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ptrdiff_t file_read(void *ctx, uint64_t off, void *dst, size_t n) {
    FILE *f=ctx;
    if(fseek(f,(long)off,SEEK_SET)) return -1;
    return (ptrdiff_t)fread(dst,1,n,f);
}

int main(int argc,char **argv) {
    /* Long, valid 44.1 kHz header; it cannot fit in either the old 64-byte
       peek or a single 512-byte decoder step. No retail table is provided. */
    uint8_t header[2048]={0x80,0,7,0xfc,3,18,4,2,0,0,0xac,0x44,0,0,0,32,1,0xf4,3};
    memcpy(header+sizeof(header)-6,"(c)CRI",6);
    FILE *f=tmpfile(); assert(f && fwrite(header,1,sizeof header,f)==sizeof header);
    struct kosdec_acx a={.read_at=file_read,.context=f,.bytes=sizeof header};
    struct kosdec_acx_member m={&a,0,0,sizeof header};
    struct kosdec_adx_info info;
    assert(dotr_bgm_member_info(&m,&info)==0 && info.sample_rate==44100 &&
           info.total_frames==32 && !info.loop.present);
    --m.bytes; assert(dotr_bgm_member_info(&m,&info)==-EBADMSG);
    ++m.bytes; assert(!fseek(f,-1,SEEK_END) && fputc('X',f)!=EOF);
    assert(dotr_bgm_member_info(&m,&info)<0); fclose(f);
    for(int i=1;i<argc;++i) {
        f=fopen(argv[i],"rb"); assert(f && !fseek(f,0,SEEK_END));
        long size=ftell(f); assert(size>0);
        assert(kosdec_acx_open(&a,file_read,f,size)==KOSDEC_ACX_OK);
        for(unsigned j=0;j<a.count;++j) {
            assert(kosdec_acx_get(&a,j,&m)==KOSDEC_ACX_OK && !dotr_bgm_member_info(&m,&info));
            printf("%s %u %u %u %u %u %u\n",argv[i],j,info.sample_rate,info.total_frames,
                   info.inserted_frames,info.loop.start_frame,info.loop.end_frame);
        }
        fclose(f);
    }
    return 0;
}
