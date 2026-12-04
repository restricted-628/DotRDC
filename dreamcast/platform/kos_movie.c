/* Native NTSC-U movie handoff. Prepared SFDs, not renamed PSS payloads. */
#include <kos.h>
#include <dc/sound/stream.h>
#include <kosdec/sfd_playback.h>
#include <kosdec/sfd_system.h>
#include <malloc.h>
#include <errno.h>
#include <string.h>
#include "dreamcast/pad.h"

extern int dotr_display_movie(const uint8_t *,const uint8_t *,const uint8_t *);

static const char *movie_path(const char *name) {
    if(!name) return NULL;
    const char *leaf=strrchr(name,'/');
    leaf=leaf ? leaf+1 : name;
    if(!strcmp(leaf,"OPMV_US.PSS")) return "/cd/MOVIE/OPMV_US.SFD";
    if(!strcmp(leaf,"EDMV_A5.PSS")) return "/cd/MOVIE/EDMV_A5.SFD";
    if(!strcmp(leaf,"EDMV_C5.PSS")) return "/cd/MOVIE/EDMV_C5.SFD";
    return NULL;
}

int dotr_movie_play(const char *name,int audio,int allow_skip) {
    const char *file=movie_path(name);
    if(!file) { errno=EINVAL; return -1; }
    const struct kosdec_sfd_playback_config config={
        .title={.profile=KOSDEC_SFD_PICTURE_640X480,.video_coded_bytes=131072,
                .input_queue_bytes=32768,.picture_slots=4,.expose_audio=true},
        .audio_coded_bytes=4096,.pcm_frames=12288,.ring_frames=8192,
        .cadence=vid_mode->cable_type==CT_VGA ? KOSDEC_SFD_VSYNC_VGA :
                 vid_mode->flags & VID_PAL ? KOSDEC_SFD_VSYNC_PAL : KOSDEC_SFD_VSYNC_NTSC
    };
    struct kosdec_sfd_workspace_requirements req;
    if(!kosdec_sfd_playback_measure(&config,&req)) { errno=EINVAL; return -1; }
    struct kosdec_sfd_title_storage area={.memory=memalign(req.alignment,req.bytes),.bytes=req.bytes};
    struct kosdec_sfd_playback_parts parts={0};
    struct kosdec_sfd_system fields={0};
    unsigned last=0,held=0,shown=0;
    int error=ENOMEM,hook=0,created=0;
    if(!area.memory) goto end;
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
    free(area.memory);
    if(error) { printf("DotR: %s playback error %d\n",file,error); errno=error; return -1; }
    return (int)held;
}
