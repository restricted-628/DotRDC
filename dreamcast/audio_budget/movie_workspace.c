/* SH-4 allocation-size probe for the existing kos_movie.c configuration. */
#include <kosdec/sfd_playback.h>

static struct kosdec_sfd_workspace_requirements workspace;
static int measured;

__attribute__((noinline)) int workspace_result(void) {
    return !measured;
}

int main(void) {
    const struct kosdec_sfd_playback_config config = {
        .title = {
            .profile = KOSDEC_SFD_PICTURE_640X480,
            .video_coded_bytes = 131072, .input_queue_bytes = 32768,
            .picture_slots = 4, .expose_audio = true
        },
        .audio_coded_bytes = 4096, .pcm_frames = 12288, .ring_frames = 8192,
        .cadence = KOSDEC_SFD_VSYNC_NTSC
    };
    measured = kosdec_sfd_playback_measure(&config, &workspace);
    return workspace_result();
}
