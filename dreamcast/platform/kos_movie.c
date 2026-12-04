/* Native NTSC-U movie handoff. Prepared SFDs, not renamed PSS payloads. */
#include <kos.h>
#include <arch/mmu.h>
#include <dc/cache.h>
#include <dc/sound/stream.h>
#include <kosdec/sfd_playback.h>
#include <kosdec/sfd_system.h>
#include <malloc.h>
#include <errno.h>
#include <string.h>
#include "dreamcast/pad.h"

extern int dotr_display_movie(const uint8_t *,const uint8_t *,const uint8_t *);

enum {
    movie_ram_base = 0x8c000000,
    movie_stock_ram_bytes = 16 * 1024 * 1024,
    movie_cache_line_bytes = 32,
    movie_cache_color = 1u << 25
};

struct movie_decoder_storage {
    void *backing;
    void *view;
    size_t bytes;
    bool owns_lock;
    bool restore_oix;
};

static bool movie_cache_owned;

static void movie_decoder_close(struct movie_decoder_storage *storage) {
    if(!storage->owns_lock)
        return;

    /* All decoder and presentation users must already have retired. */
    if(storage->view)
        dcache_purge_range((uintptr_t)storage->view, storage->bytes);
    if(storage->restore_oix)
        cache_write_ccr(CCR_OIX, 0);
    free(storage->backing);
    *storage=(struct movie_decoder_storage){0};
    int irq = irq_disable();
    movie_cache_owned = false;
    irq_restore(irq);
}

static int movie_cache_begin(struct movie_decoder_storage *storage) {
    int irq = irq_disable();
    bool already_owned = movie_cache_owned;
    movie_cache_owned = true;
    irq_restore(irq);
    if(already_owned)
        return EBUSY;
    storage->owns_lock = true;

    volatile const uint32_t *ccr = (volatile const uint32_t *)0xff00001c;
    uint32_t saved_ccr = *ccr;
    if(mmu_enabled() || (saved_ccr & CCR_ORA) || !(saved_ccr & CCR_OCE))
        return ENOTSUP;

    if(!(saved_ccr & CCR_OIX)) {
        cache_write_ccr(CCR_OIX, CCR_OIX);
        storage->restore_oix = true;
    }

    uint32_t mcr = *(volatile const uint32_t *)0xff800014;
    uint32_t bcr1 = *(volatile const uint32_t *)0xff800000;
    unsigned amx = (mcr >> 3) & 7u;
    unsigned dram = (bcr1 >> 2) & 7u;
    /* AMX3 needs a translated A25 view. Direct A25 is valid in AMX2/4. */
    if(!(*ccr & CCR_OIX) || (amx != 2 && amx != 4) ||
       ((mcr >> 7) & 3u) || (dram != 2 && dram != 3) ||
       HW_MEMSIZE != movie_stock_ram_bytes)
        return ENOTSUP;

    return 0;
}

static int movie_decoder_allocate(struct movie_decoder_storage *storage,
                                  size_t bytes, size_t alignment) {
    if(!bytes || bytes > movie_stock_ram_bytes)
        return EINVAL;
    if(alignment < movie_cache_line_bytes)
        alignment = movie_cache_line_bytes;
    storage->bytes = (bytes + movie_cache_line_bytes - 1) &
                     ~(size_t)(movie_cache_line_bytes - 1);
    storage->backing = memalign(alignment, storage->bytes);
    if(!storage->backing)
        return ENOMEM;

    uintptr_t backing = (uintptr_t)storage->backing;
    uintptr_t end = (uintptr_t)movie_ram_base + movie_stock_ram_bytes;
    if(backing < movie_ram_base || backing >= end ||
       storage->bytes > end - backing)
        return EFAULT;

    /* Transfer exclusive CPU use from the heap view to the A25 view. */
    volatile uint32_t *probe = storage->backing;
    probe[0] = 0x731ae902u;
    probe[1] = 0x5ce843bdu;
    dcache_purge_range(backing, storage->bytes);
    storage->view = (void *)(backing | movie_cache_color);
    probe = storage->view;
    if(probe[0] != 0x731ae902u || probe[1] != 0x5ce843bdu)
        return EIO;
    return 0;
}

static const char *movie_path(const char *name) {
    if(!name) return NULL;
    const char *leaf=strrchr(name,'/');
    leaf=leaf ? leaf+1 : name;
    if(!strcmp(leaf,"OPMV_US.PSS")) return "/cd/MOVIE/OPMV_US.SFD";
    if(!strcmp(leaf,"EDMV_A5.PSS")) return "/cd/MOVIE/EDMV_A5.SFD";
    if(!strcmp(leaf,"EDMV_C5.PSS")) return "/cd/MOVIE/EDMV_C5.SFD";
    return NULL;
}

int dotr_movie_play(const char *name,int audio,int allow_skip,bool use_indexed_decoder) {
    const char *file=movie_path(name);
    if(!file) { errno=EINVAL; return -1; }
    struct movie_decoder_storage decoder={0};
    struct kosdec_sfd_title_storage area={0};
    struct kosdec_sfd_playback_parts parts={0};
    struct kosdec_sfd_system fields={0};
    unsigned last=0,held=0,shown=0;
    int error=0,hook=0,created=0;

    if(use_indexed_decoder) {
        error=movie_cache_begin(&decoder);
        if(error==ENOTSUP) {
            /* Non-stock controllers keep the existing movie route. */
            movie_decoder_close(&decoder);
            error=0;
        } else if(error) goto end;
    }
    const struct kosdec_sfd_playback_config config={
        .title={.profile=KOSDEC_SFD_PICTURE_640X480,.video_coded_bytes=131072,
                .input_queue_bytes=32768,.picture_slots=4,.expose_audio=true,
                .external_decoder=decoder.owns_lock},
        .audio_coded_bytes=4096,.pcm_frames=12288,.ring_frames=8192,
        .cadence=vid_mode->cable_type==CT_VGA ? KOSDEC_SFD_VSYNC_VGA :
                 vid_mode->flags & VID_PAL ? KOSDEC_SFD_VSYNC_PAL : KOSDEC_SFD_VSYNC_NTSC
    };
    struct kosdec_sfd_workspace_requirements req;
    if(!kosdec_sfd_playback_measure(&config,&req)) {error=EINVAL; goto end;}
    area.memory=memalign(req.alignment,req.bytes);
    area.bytes=req.bytes;
    if(!area.memory) {error=ENOMEM; goto end;}
    if(decoder.owns_lock) {
        error=movie_decoder_allocate(&decoder,req.decoder_bytes,req.decoder_alignment);
        if(error) goto end;
        area.decoder_memory=decoder.view;
        area.decoder_bytes=decoder.bytes;
    }
    if(!kosdec_sfd_playback_workspace_init(&area,&config,NULL,&parts)) {error=EINVAL; goto end;}
    created=1;
    if(!kosdec_sfd_playback_set_audio_enabled(parts.playback,audio!=0)) {error=EINVAL; goto end;}
    if(audio && snd_stream_init_ex(2,16384)<0) {error=errno ? errno : EIO; goto end;}
    if((error=kosdec_sfd_system_init(&fields))) goto end;
    hook=1;
    if(kosdec_sfd_player_start_file(parts.title.player,file)!=KOSDEC_SFD_PLAYER_OK) {
        error=errno ? errno : EIO; goto end;
    }
    while(!kosdec_sfd_playback_finished(parts.playback)) {
        struct dotr_pad_sample pad;
        held=dotr_pad_sample(0,&pad) ? pad.buttons : 0;
        if(allow_skip && shown>10 && (held & ~last & 0x8e0)) break;
        last=held;
        if((error=kosdec_sfd_system_service_playback(&fields,parts.playback))) break;
        struct kosdec_sfd_mpeg_frame frame;
        enum kosdec_sfd_present_result r=kosdec_sfd_present_pull(parts.title.present,&frame);
        if(r==KOSDEC_SFD_PRESENT_FRAME || r==KOSDEC_SFD_PRESENT_UNTIMED) {
            if(frame.profile!=config.title.profile) error=EINVAL;
            else if(dotr_display_movie(frame.y,frame.cb,frame.cr)<0) error=errno ? errno : EIO;
            if(kosdec_sfd_present_release(parts.title.present)!=KOSDEC_SFD_PRESENT_OK) error=EIO;
            if(error) break;
            ++shown;
        } else if(r==KOSDEC_SFD_PRESENT_EMPTY || r==KOSDEC_SFD_PRESENT_NO_CLOCK ||
                  r==KOSDEC_SFD_PRESENT_EARLY) thd_pass();
        else {error=EIO; break;}
    }
end:
    /* Never return to a caller that can restart sound, or free a workspace,
       while a device or field callback can still refer to it. */
    if(created && kosdec_sfd_playback_destroy(&parts,2000))
        arch_panic("DotR: movie playback owner did not retire");
    if(hook && kosdec_sfd_system_finish(&fields))
        arch_panic("DotR: movie field hook did not retire");
    movie_decoder_close(&decoder);
    free(area.memory);
    if(error) { printf("DotR: %s playback error %d\n",file,error); errno=error; return -1; }
    return (int)held;
}
