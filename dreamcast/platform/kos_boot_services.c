#include <dc/video.h>
#include <dc/maple.h>
#include <dc/vmufs.h>
#include <dc/vmu_pkg.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "dreamcast/save.h"
#include <kos/fs.h>
#include <fcntl.h>
#include "dreamcast/scanout.h"

#ifdef __sh__
#include <kos/init.h>
/* Load and execute the game's overlays in directly mapped P1 RAM. */
KOS_INIT_FLAGS(INIT_DEFAULT & ~INIT_MMU);
#endif

/* Taku uses one outstanding memory-card command on its game thread. Map
 * controller port 0/1, slot 0 to A1/B1, never to "first VMU found". */
static struct {
    int active, cmd, result;
    int *type, *free_kib, *formatted;
    vmufs_request_t *req;
    vmufs_volume_info_t volume;
} mc;
static int mc_open;
static vmufs_request_t *save_req;
static uint8_t *save_file;
static const char save_name[]="DOTR-SAVE", save_id[]="DotRDC";

static maple_device_t *save_device(int port) {
    if((unsigned)port>1 || !mc_open) return NULL;
    maple_device_t *d=maple_enum_dev(port,1);
    return d && (d->info.functions&MAPLE_FUNC_MEMCARD) ? d : NULL;
}
unsigned dotr_vms_blocks(const uint8_t *record) {
    size_t n=dotr_save_encode(record,NULL,0);
    return n ? (sizeof(vmu_hdr_t)+n+511)/512 : 0;
}
int dotr_vms_fits(int port,const uint8_t *record) {
    unsigned blocks=dotr_vms_blocks(record);
    maple_device_t *d=save_device(port);
    vmufs_volume_info_t v;
    if(!blocks || !d || vmufs_get_volume_info(d,&v)<0 ||
       (v.state!=VMUFS_VOLUME_READY && v.state!=VMUFS_VOLUME_DEGRADED)) return -1;
    return v.validation.free_blocks>=blocks;
}
int dotr_vms_exists(int port) {
    maple_device_t *d=save_device(port);
    vmu_dir_t entry;
    if(!d) return -1;
    errno=0;
    if(vmufs_get_file_info(d,save_name,&entry)==0) return 1;
    return errno==ENOENT ? 0 : -1;
}
static int load_record(maple_device_t *d,uint8_t *scratch) {
    void *file=NULL;
    int bytes=0, ok=0;
    vmu_pkg_t pkg;
    if(!d || !scratch || vmufs_read(d,save_name,&file,&bytes)<0) return 0;
    if(bytes>0 && vmu_pkg_parse(file,(size_t)bytes,&pkg)==0 &&
       !strcmp(pkg.app_id,save_id) && pkg.data_len>0)
        ok=dotr_save_decode(pkg.data,(size_t)pkg.data_len,scratch);
    free(file);
    return ok;
}
int dotr_vms_load(int port,uint8_t *scratch) { return load_record(save_device(port),scratch); }
int dotr_vms_writing(void) { return save_req!=NULL; }
/* Poll result: 0 pending, 1 committed, -2 insufficient space, -1 failure.
 * A failed post-commit cleanup is not an invitation to retry the write. */
int dotr_vms_finish(int wait) {
    vmufs_request_status_t s;
    if(!save_req) return -1;
    int rv=wait ? vmufs_request_wait(save_req,0,&s) : vmufs_request_get_status(save_req,&s);
    if(rv<0 || s.state==VMUFS_REQUEST_QUEUED || s.state==VMUFS_REQUEST_RUNNING) return 0;
    if(vmufs_request_destroy(save_req)<0) return 0;
    free(save_file); save_file=NULL; save_req=NULL;
    if(s.state==VMUFS_REQUEST_COMPLETE && s.result==0) return 1;
    if(s.committed && s.result==-8) {
        printf("DotR: VMU save committed; old blocks could not be reclaimed\n");
        return 1;
    }
    return s.result==-7 || s.error==ENOSPC ? -2 : -1;
}
int dotr_vms_write(int port,const uint8_t *record,const uint8_t *old) {
    maple_device_t *d=save_device(port);
    if(!d || save_req || !record) return -1;
    if(old) {
        /* Refuse a foreign, damaged or changed save in the confirmation
         * window. Never turn a failed exclusive create into an overwrite. */
        uint8_t *previous=malloc(DOTR_SAVE_BYTES);
        int same=previous && load_record(d,previous) && !memcmp(previous,old,DOTR_SAVE_BYTES);
        free(previous);
        if(!same) return -1;
    }
    size_t len=dotr_save_encode(record,NULL,0);
    uint8_t *payload=malloc(len);
    if(!payload) return -1;
    vmu_pkg_t pkg={0};
    strcpy(pkg.app_id,save_id);
    strcpy(pkg.desc_short,"DotRDC save");
    strcpy(pkg.desc_long,"Duelists of the Roses");
    pkg.data=payload; pkg.data_len=(int)len;
    int bytes=0;
    int built=dotr_save_encode(record,payload,len)==len && vmu_pkg_build(&pkg,&save_file,&bytes)==0;
    free(payload);
    if(!built) return -1;
    save_req=vmufs_write_async(d,save_name,save_file,bytes,old?VMUFS_OVERWRITE:0,NULL,NULL);
    if(!save_req) { free(save_file); save_file=NULL; return -1; }
    return 0;
}

/* Original mcInit binds the service; absence of media isn't an init error.
 * The KOS VMU root exists even when no unit is plugged in. No card writes. */
int dotr_card_service_ready(void) {
    file_t root=fs_open("/vmu",O_RDONLY|O_DIR);
    if(root==FILEHND_INVALID) return 0;
    if(fs_close(root)<0) return 0;
    mc_open=1;
    return 1;
}

int func_00194380(int port,int slot,int *type,int *space,int *formatted) {
    if(mc.active) return -200;
    if(!mc_open) return -100;
    if((unsigned)port>1 || slot!=0) return -210;
    mc.result=0;
    maple_device_t *dev=maple_enum_dev(port,slot+1);
    if(dev && (dev->info.functions&MAPLE_FUNC_MEMCARD)) {
        mc.req=vmufs_get_volume_info_async(dev,&mc.volume,NULL,NULL);
        if(!mc.req) {
            /* The game consumes card errors through mcSync. */
            mc.result=-5;
        }
    }
    mc.active=1; mc.cmd=1;
    mc.type=type; mc.free_kib=space; mc.formatted=formatted;
    return 0;
}

static int finish_info(int poll,int publish,int *cmd,int *result) {
    if(!mc.active) return -1;
    int type=0,kib=0,formatted=0;
    if(cmd) *cmd=mc.cmd;
    if(mc.req) {
        vmufs_request_status_t s;
        int r=poll?vmufs_request_get_status(mc.req,&s):vmufs_request_wait(mc.req,0,&s);
        if(r<0 || s.state==VMUFS_REQUEST_QUEUED || s.state==VMUFS_REQUEST_RUNNING)
            return 0;
        if(vmufs_request_destroy(mc.req)<0) return 0;
        mc.req=NULL;
        if(s.state!=VMUFS_REQUEST_COMPLETE || s.result!=0) mc.result=-5;
        else if(mc.volume.state==VMUFS_VOLUME_UNFORMATTED) {
            /* Use the game's unusable-card notice. DotRDC cannot format a VMU. */
            type=1;
        } else if(mc.volume.state==VMUFS_VOLUME_READY || mc.volume.state==VMUFS_VOLUME_DEGRADED) {
            type=2; formatted=1; kib=(int)(mc.volume.validation.free_blocks/2);
        } else mc.result=-5; /* Do not offer to format a corrupt/unknown volume. */
    }
    if(publish) {
        if(mc.type) *mc.type=type;
        if(mc.free_kib) *mc.free_kib=kib;
        if(mc.formatted) *mc.formatted=formatted;
        if(result) *result=mc.result;
    }
    mc.active=0; mc.type=mc.free_kib=mc.formatted=NULL;
    return 1;
}
int func_00194248(int mode,int *cmd,int *result) {
    return finish_info(mode!=0,1,cmd,result);
}
int dotr_card_service_end(void) {
    if(save_req && dotr_vms_finish(1)==0) return 0;
    if(mc.active && finish_info(0,0,NULL,NULL)!=1) return 0;
    mc_open=0;
    return 1;
}
extern int *sceGsGetGParam(void);
int sceGsSyncV(int mode) {
    (void)mode; /* original waits regardless of this argument */
    vid_scanout_status_t s;
    vid_waitvbl();
    if(!((short *)sceGsGetGParam())[0]) return 1;
    if(vid_get_scanout_status(&s)<0) return -1;
    return s.field;
}

#if defined(__sh__) || defined(DOTR_BOOT_FRAME_TEST)
#include <arch/arch.h>
#include <dc/minifont.h>
#include <unistd.h>

/* Only after the first /cd probe failed and before game display admission. */
void dotr_boot_disc_failure(void) {
    static const char message[] = "Could not read the DotRDC game disc.";
    static const char hint[] = "Insert the game disc, then start again.";
    enum { x = 32, y = 48, line_step = 24, glyph_width = 8,
           glyph_height = 16, message_seconds = 3 };
    vid_framebuffer_info_t fb;

    /* Let libc and KOS retire owners before entering the system menu. */
    arch_set_exit_path(ARCH_EXIT_MENU);
    if(vid_get_framebuffer_info(VID_FRAMEBUFFER_DISPLAYED, &fb) < 0 ||
       !fb.address || fb.index < 0 || fb.pixel_mode != PM_RGB565 ||
       fb.stride_bytes != fb.width * sizeof(uint16_t) ||
       fb.height < y + line_step + glyph_height ||
       fb.width < x + (sizeof(hint) - 1) * glyph_width ||
       fb.capacity_bytes < (size_t)fb.stride_bytes * fb.height)
        return;

    uint16_t *screen = fb.address;
    minifont_draw_str(screen + y * fb.width + x, fb.width, message);
    minifont_draw_str(screen + (y + line_step) * fb.width + x, fb.width, hint);
    sleep(message_seconds);
}
#endif
