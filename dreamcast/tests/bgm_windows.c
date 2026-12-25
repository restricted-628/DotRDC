/* Compare the producer's actual borrowed spans to libACX through every
 * header, ending and loop. Deliberately delay DMA and destruction. No output. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "adx_buffered_input.h"
#include "../platform/bgm_member.h"

enum { CACHE=32768, FILEHND_INVALID=-1, CDROM_REQUEST_RUNNING, CDROM_REQUEST_QUEUED,
       CDROM_REQUEST_COMPLETE };
static struct {
    int fd;
    unsigned bytes;
    struct kosdec_acx archive;
    struct kosdec_acx_member member;
    _Alignas(32) uint8_t cache[CACHE];
} music;
static const char *directory;
static uint8_t *file;
static unsigned length, cursor, submissions, pending, wraps;
enum { FS_ISO9660_BACKEND_DIRECT, ERR_OK, CD_CDROM_XA, CD_CDI,
       GDROM_DIRECT_SECTOR_MODE2_FORM1, GDROM_DIRECT_SECTOR_MODE1,
       ISO9660_FILE_DIRECTORY=2, ISO9660_FILE_MULTI_EXTENT=128 };
typedef int gdrom_direct_sector_type_t;
typedef struct { int status_valid,result; struct { int disc_type; } status; } gdrom_direct_probe_result_t;
typedef struct { unsigned size,extent_lba,extent_fad,sector_count,ext_attr_length,file_unit_size,
                          interleave_gap,flags; } iso9660_file_info_t;
static unsigned family,lookups;
static int fs_iso9660_get_backend(void) { return FS_ISO9660_BACKEND_DIRECT; }
static int gdrom_direct_probe(gdrom_direct_probe_result_t *p,unsigned timeout) {
    *p=(gdrom_direct_probe_result_t){1,ERR_OK,{CD_CDROM_XA}};
    return 0;
}
static FILE *volume(unsigned id,unsigned *size) {
    char local[1024];
    snprintf(local,sizeof local,"%s/F%04u.ACX",directory,id);
    FILE *f=fopen(local,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    *size=ftell(f);
    rewind(f);
    return f;
}
static int fs_iso9660_get_path_info(const char *path,iso9660_file_info_t *f) {
    unsigned id,size;
    assert(sscanf(path,"/cd/BGM/F%04u.ACX",&id)==1);
    fclose(volume(id,&size));
    unsigned lba=(id+1)*65536;
    *f=(iso9660_file_info_t){size,lba,lba+150,(size+2047)/2048,0,0,0,0};
    ++lookups;
    return 0;
}
typedef struct { uint8_t *dst; size_t bytes; } cdrom_request_t;
typedef struct { int state,error; size_t data_bytes,completed_bytes; } cdrom_request_status_t;
static cdrom_request_t request;
static cdrom_request_t *gdrom_direct_read_sectors_dma_async(void *dst,unsigned fad,size_t n,
        gdrom_direct_sector_type_t mode,unsigned timeout,void *result,void *cb,void *arg) {
    assert(!pending && !((uintptr_t)dst&31) && mode==GDROM_DIRECT_SECTOR_MODE2_FORM1);
    assert(fad>=(family+1)*65536+150 && fad<(family+2)*65536);
    cursor=(fad-(family+1)*65536-150)*2048;
    assert(cursor<length && n<=(length-cursor+2047)/2048);
    pending=3;
    ++submissions;
    memset(dst,0xff,n*2048);
    request=(cdrom_request_t){dst,n*2048};
    return &request;
}
static int cdrom_request_get_status(cdrom_request_t *r, cdrom_request_status_t *s) {
    assert(r==&request && pending);
    if(pending==3) { --pending; s->state=CDROM_REQUEST_RUNNING; return 0; }
    *s=(cdrom_request_status_t){CDROM_REQUEST_COMPLETE,0,r->bytes,r->bytes};
    memcpy(r->dst,file+cursor,length-cursor<r->bytes ? length-cursor : r->bytes);
    return 0;
}
static int cdrom_request_destroy(cdrom_request_t *r) { return --pending ? -1 : 0; }
static void cdrom_request_cancel(cdrom_request_t *r) {}
static void thd_pass(void) {}
static unsigned timer_ms_gettime64(void) { return 0; }
#include "../platform/bgm_disc.inc"

static ptrdiff_t reference(void *ctx,uint64_t pos,void *out,size_t n) {
    assert(pos+n<=length);
    memcpy(out,file+pos,n);
    return n;
}

int main(int argc,char **argv) {
    static const unsigned rows[][4]={
#define DOTR_BGM_MEMBER_INDEX
#include "bgm_volumes.generated.h"
    };
    assert(argc==2);
    directory=argv[1];
    assert(!disc_mount());
    const unsigned mounted=lookups;
    unsigned count=sizeof(rows)/sizeof(*rows);
    unsigned long total=0;
    for(unsigned i=0;i<count;++i) {
        unsigned id=rows[i][0];
        family=id%1000;
        FILE *f=volume(family,&length);
        file=malloc(length);
        assert(file && fread(file,1,length,f)==length);
        fclose(f);
        assert(!disc_open_member(id));
        struct kosdec_acx index;
        struct kosdec_acx_member m;
        assert(kosdec_acx_open(&index,reference,NULL,length)==KOSDEC_ACX_OK);
        assert(kosdec_acx_get(&index,id/1000,&m)==KOSDEC_ACX_OK);
        assert(m.bytes==music.member.bytes && m.offset==music.member.offset);
        const uint8_t *view=NULL;
        size_t n;
        int rc;
        do { rc=disc_window(m.offset,&view,&n); } while(rc>0);
        struct kosdec_adx_info info;
        assert(!rc && !dotr_bgm_member_info(&music.member,&info));
        struct dotr_adx_input input;
        assert(!dotr_adx_input_init(&input,1,m.bytes,member_window,&music.member));
        for(unsigned pass=0;pass<=info.loop.present;++pass) {
            unsigned start=pass ? info.loop.start_byte : 0;
            unsigned end=pass ? info.loop.end_byte : m.bytes;
            assert(start<end && end<=m.bytes);
            wraps+=pass;
            unsigned waits=0;
            for(unsigned pos=start;pos<end;) {
                uint8_t block[512];
                unsigned take=pos<info.header_bytes ? info.header_bytes-pos : 36;
                if(take>end-pos) take=end-pos;
                assert(take<=sizeof block);
                struct kosdec_adx_input_result r=dotr_adx_input_read(&input,pos,block,take);
                if(r.status==KOSDEC_ADX_INPUT_WAIT) {
                    assert(++waits<12 && dotr_adx_input_refill(&input,1)>=0);
                    continue;
                }
                assert(r.status==KOSDEC_ADX_INPUT_DATA && r.bytes && r.bytes<=take);
                assert(!memcmp(block,file+m.offset+pos,r.bytes));
                pos+=r.bytes;
                total+=r.bytes;
                waits=0;
            }
        }
        assert(!disc_drain());
        assert(!pending && lookups==mounted);
        free(file);
    }
    printf("windows=%u cues=%u loops=%u bytes=%lu requests=%u\n",
           WINDOWS,count,wraps,total,submissions);
}
