/* Native SFX disc owner. The two battle sides may independently own
 * images for the same archive member. No legacy EE/IOP staging window. */
#include "dreamcast/file_disc.h"
#include "dreamcast/sfx_bank.h"
#include <stdlib.h>

static int open_bank(unsigned slot,unsigned member) {
    char monster[]="SFX/M000.SFB";
    const char *name;
    if(slot>3) return -1;
    if(slot<2) {
        if(member) return -1;
        name=slot ? "SFX/CARD00.SFB" : "SFX/SYSTEM0.SFB";
    } else {
        if(member>=DOTR_SFX_MONSTERS) return -1;
        monster[5]+=(char)(member/100);
        monster[6]+=(char)(member/10%10);
        monster[7]+=(char)(member%10);
        name=monster;
    }
    return dotr_disc_open(name);
}

int dotr_sfx_read_begin(struct dotr_sfx_read *r,unsigned slot,unsigned member) {
    if(!r || r->request || r->storage) return 0;
    int fd=open_bank(slot,member);
    if(fd<0) return 0;
    int n=dotr_disc_size(fd);
    /* Each image must fit stock main RAM alongside the game. Current asset
     * gate separately measures the high-water mark of converted groups. */
    uint8_t *data=n>0 && n<=2*1024*1024 && !(n&31) ? aligned_alloc(32,n) : NULL;
    void *req=data ? dotr_disc_submit(fd,0,data,n) : NULL;
    if(!req) { free(data); dotr_disc_close(fd); return 0; }
    r->storage=data; r->bytes=n; r->request=req; r->fd=fd;
    return 1;
}

int dotr_sfx_read_poll(struct dotr_sfx_read *r) {
    if(!r || !r->request) return r && r->bank.image ? 1 : -1;
    int status=dotr_disc_retire(r->request,r->bytes);
    if(!status) return 0;
    r->request=NULL;
    dotr_disc_close(r->fd);
    if(status>0 && dotr_sfx_bank_open(&r->bank,r->storage,r->bytes)) return 1;
    dotr_sfx_read_drop(r);
    return -1;
}

int dotr_sfx_read_drop(struct dotr_sfx_read *r) {
    if(!r || r->request) return 0;
    free(r->storage);
    *r=(struct dotr_sfx_read){0};
    return 1;
}

/* Live bank owner: one fixed sector for a pooled monster, or a header
 * followed by a directory for a standalone bank. Retain the same fd
 * for this side's wave reads, including same-monster battles. */
int dotr_sfx_meta_begin(struct dotr_sfx_read *r,unsigned slot,unsigned member) {
    if(!r || r->storage || r->request) return 0;
#ifdef DOTR_DC_SHARED_MONSTER_SFX
    if(slot>=2) {
        if(slot>3 || member>=DOTR_SFX_MONSTERS) return 0;
        int fd=dotr_disc_open("SFX/MONSTER.SFA");
        if(fd<0) return 0;
        int n=dotr_disc_size(fd);
        uint8_t *p=n>DOTR_SFX_MONSTERS*DOTR_SFX_SECTOR && !(n%DOTR_SFX_SECTOR)
                    ? aligned_alloc(32,DOTR_SFX_SECTOR) : NULL;
        void *request=p ? dotr_disc_submit(fd,member*DOTR_SFX_SECTOR,p,DOTR_SFX_SECTOR) : NULL;
        if(!request) { free(p); dotr_disc_close(fd); return 0; }
        *r=(struct dotr_sfx_read){.storage=p,.request=request,.fd=fd,.bytes=n,
                                 .directory_bytes=DOTR_SFX_SECTOR,.pool_index=member+1};
        return 1;
    }
#endif
    int fd=open_bank(slot,member);
    if(fd<0) return 0;
    int n=dotr_disc_size(fd);
    uint8_t *p=n>=32 && n<=2*1024*1024 && !(n&31) ? aligned_alloc(32,32) : NULL;
    void *request=p ? dotr_disc_submit(fd,0,p,32) : NULL;
    if(!request) { free(p); dotr_disc_close(fd); return 0; }
    *r=(struct dotr_sfx_read){.storage=p,.request=request,.fd=fd,.bytes=n};
    return 1;
}

int dotr_sfx_meta_poll(struct dotr_sfx_read *r,const uint8_t *const *waves) {
    if(!r || !r->storage || !waves) return -1;
    if(!r->request) return r->bank.image ? 1 : -1;
    int done=dotr_disc_retire(r->request,r->directory_bytes ? r->directory_bytes : 32);
    if(!done) return 0;
    r->request=NULL;
    if(done<0) return -1;
#ifdef DOTR_DC_SHARED_MONSTER_SFX
    if(r->pool_index)
        return dotr_sfx_pool_directory(&r->bank,r->storage,r->bytes,r->pool_index-1,waves) ? 1 : -1;
#endif
    if(!r->directory_bytes) {
        unsigned n=dotr_sfx_directory_size(r->storage,r->bytes);
        if(!n) return -1;
        uint8_t *p=aligned_alloc(32,(n+31)&~31u);
        if(!p) return -1;
        free(r->storage); r->storage=p; r->directory_bytes=n;
        r->request=dotr_disc_submit(r->fd,0,p,n);
        return r->request ? 0 : -1;
    }
    return dotr_sfx_bank_directory(&r->bank,r->storage,r->directory_bytes,r->bytes,waves) ? 1 : -1;
}

void dotr_sfx_meta_close(struct dotr_sfx_read *r) {
    if(r->request || !r->storage) return;
    dotr_disc_close(r->fd);
    dotr_sfx_read_drop(r);
}
