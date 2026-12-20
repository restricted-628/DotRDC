/* One native RGB565 texture and two aligned SH-4 decode buffers. The
 * preceding PVR ticket retires before DMA replaces its texture. */
#include <lz4.h>

enum { ENDING_W=512, ENDING_H=256, ENDING_BYTES=ENDING_W*ENDING_H*2,
       ENDING_FPS=15, ENDING_MUSIC=90 };
static struct {
    FILE *file;
    uint32_t *frame,*delta;
    uint8_t *input,*file_buffer;
    pvr_ptr_t texture;
    pvr_poly_hdr_t header;
    unsigned frames,decoded;
    uint64_t epoch;
    bool admitted,failed;
} lancaster_ending;

static void lancaster_ending_release(void) {
    if(lancaster_ending.texture) {
        if(last_render.id!=PVR_RENDER_ID_INVALID)
            assert(!pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000));
        pvr_mem_free(lancaster_ending.texture);
    }
    if(lancaster_ending.file)fclose(lancaster_ending.file);
    if(lancaster_ending.admitted)platform_music(-1,0);
    free(lancaster_ending.frame);free(lancaster_ending.delta);
    free(lancaster_ending.input);free(lancaster_ending.file_buffer);
    memset(&lancaster_ending,0,sizeof(lancaster_ending));
}
static bool lancaster_ending_open(void) {
    lancaster_ending.file=fopen("/cd/ASSETS/LANCEND.VID","rb");
    lancaster_ending.file_buffer=malloc(128*1024);
    if(!lancaster_ending.file||!lancaster_ending.file_buffer||
       setvbuf(lancaster_ending.file,(char *)lancaster_ending.file_buffer,_IOFBF,128*1024))return false;
    uint32_t header[4];
    if(fread(header,1,sizeof(header),lancaster_ending.file)!=sizeof(header)||
       header[0]!=0x31564d44||header[1]!=1800||header[2]!=ENDING_FPS||header[3]!=ENDING_BYTES)return false;
    lancaster_ending.frames=header[1];
    lancaster_ending.frame=memalign(32,ENDING_BYTES);
    lancaster_ending.delta=memalign(32,ENDING_BYTES);
    lancaster_ending.input=memalign(32,ENDING_BYTES);
    lancaster_ending.texture=pvr_mem_malloc(ENDING_BYTES);
    if(!lancaster_ending.frame||!lancaster_ending.delta||
       !lancaster_ending.input||!lancaster_ending.texture)return false;
    memset(lancaster_ending.frame,0,ENDING_BYTES);
    texture_header(&lancaster_ending.header,PVR_LIST_TR_POLY,lancaster_ending.texture,
                   PVR_TXRFMT_RGB565|PVR_TXRFMT_NONTWIDDLED,ENDING_W,ENDING_H);
    return true;
}
static bool lancaster_ending_decode(void) {
    FILE *file=lancaster_ending.file;
    uint32_t bytes;
    if(fread(&bytes,1,sizeof(bytes),file)!=sizeof(bytes)||!bytes||bytes>ENDING_BYTES)return false;
    if(bytes==ENDING_BYTES) {
        if(fread(lancaster_ending.delta,1,bytes,file)!=bytes)return false;
    } else if(fread(lancaster_ending.input,1,bytes,file)!=bytes||
              LZ4_decompress_safe((const char *)lancaster_ending.input,
                  (char *)lancaster_ending.delta,bytes,ENDING_BYTES)!=ENDING_BYTES)return false;
    for(unsigned i=0;i<ENDING_BYTES/4;++i)lancaster_ending.frame[i]^=lancaster_ending.delta[i];
    ++lancaster_ending.decoded;
    return true;
}
static void lancaster_ending_prepare(bool active) {
    if(!active) {
        if(lancaster_ending.file||lancaster_ending.failed)lancaster_ending_release();
        return;
    }
    if(lancaster_ending.failed)return;
    bool first=!lancaster_ending.admitted;
    if(first&&!lancaster_ending_open())goto missing;
    uint64_t now=timer_us_gettime64();
    if(!first&&!lancaster_ending.epoch&&!platform_music_busy())lancaster_ending.epoch=now;
    unsigned target=lancaster_ending.epoch?1+(now-lancaster_ending.epoch)*ENDING_FPS/1000000:1;
    if(target>lancaster_ending.frames)target=lancaster_ending.frames;
    if(target>lancaster_ending.decoded+4)target=lancaster_ending.decoded+4;
    if(target>lancaster_ending.decoded) {
        do {
            if(!lancaster_ending_decode())goto missing;
        } while(lancaster_ending.decoded<target);
        if(last_render.id!=PVR_RENDER_ID_INVALID&&
           pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)goto missing;
        if(pvr_txr_load_dma(lancaster_ending.frame,lancaster_ending.texture,ENDING_BYTES,true,NULL,NULL)<0)
            goto missing;
    }
    if(first) {
        lancaster_ending.admitted=true;
        platform_music(ENDING_MUSIC,1);
        platform_event("CAMPAIGN_ENDING_READY",lancaster_ending.frames);
    }
    if(lancaster_ending.epoch&&lancaster_ending.decoded==lancaster_ending.frames&&
       now-lancaster_ending.epoch>=((uint64_t)lancaster_ending.frames*1000000)/ENDING_FPS)
        campaign_map_movie_done();
    return;
missing:
    lancaster_ending_release();
    lancaster_ending.failed=true;
    platform_event("CAMPAIGN_ENDING_ASSET_ERROR",2);
    campaign_map_movie_done();
}
static void lancaster_ending_draw(void) {
    if(lancaster_ending.admitted)
        quad(&lancaster_ending.header,0,0,640,480,0,0,320.0f/ENDING_W,224.0f/ENDING_H,0xffffffff);
}
