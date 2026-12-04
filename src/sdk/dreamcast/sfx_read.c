/* Native SFX disc owner. The two battle sides may independently own
 * images for the same archive member. No legacy EE/IOP staging window. */
#include "dreamcast/file_disc.h"
#include "dreamcast/sfx_bank.h"
#include <stdlib.h>

int dotr_sfx_read_begin(struct dotr_sfx_read *r,unsigned slot,unsigned member) {
    char monster[]="SFX/M000.SFB";
    const char *name;
    if(!r || r->request || r->storage || slot>3) return 0;
    if(slot<2) {
        if(member) return 0;
        name=slot ? "SFX/CARD00.SFB" : "SFX/SYSTEM0.SFB";
    } else {
        if(member>=683) return 0;
        monster[5]+=(char)(member/100);
        monster[6]+=(char)(member/10%10);
        monster[7]+=(char)(member%10);
        name=monster;
    }
    int fd=dotr_disc_open(name);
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
