/* Host-only playback preflight with the SDK decoder and game input budget. */
#include "mpeg_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static _Alignas(32) uint8_t state[8192], pictures[640 * 448 * 9 / 2], coded[98304];

static int decode(const char *path, unsigned expected) {
    FILE *f = fopen(path, "rb");
    if(!f) return 1;
    struct kosdec_sfd_demux demux;
    kosdec_sfd_demux_init(&demux);
    struct kosdec_sfd_mpeg_stream *s = kosdec_sfd_mpeg_stream_init_split(
        state, sizeof(state), pictures, sizeof(pictures), coded, sizeof(coded),
        KOSDEC_SFD_PICTURE_640X448);
    if(!s) return 2;
    unsigned n = 0;
    size_t pos = 0, end = 0;
    uint8_t bytes[32768];
    bool sealed = false;
    for(;;) {
        struct kosdec_sfd_mpeg_frame frame;
        int r = kosdec_sfd_mpeg_stream_pull(s, &frame);
        if(r == KOSDEC_SFD_MPEG_STREAM_DONE)
            break;
        if(r == KOSDEC_SFD_MPEG_STREAM_FRAME) {
            if(!frame.timing.has_pts || frame.timing.pts != n * 3000u ||
               kosdec_sfd_mpeg_stream_release(s)) return 3;
            ++n;
            continue;
        }
        if(r != KOSDEC_SFD_MPEG_STREAM_NEED_INPUT || sealed) {
            fprintf(stderr, "picture %u decoder result %d\n", n, r);
            return 4;
        }
        if(pos == end && !feof(f)) {
            pos = 0;
            end = fread(bytes, 1, sizeof(bytes), f);
            if(ferror(f)) return 5;
        }
        struct kosdec_sfd_packet p;
        size_t used;
        r = kosdec_sfd_demux_feed(&demux, bytes + pos, end - pos, feof(f), &used, &p);
        pos += used;
        if(r == KOSDEC_SFD_DEMUX_NEED_INPUT && used) continue;
        if(r == KOSDEC_SFD_DEMUX_DONE) {
            sealed = true;
            if(kosdec_sfd_mpeg_stream_finish(s)) return 6;
            continue;
        }
        if(r != KOSDEC_SFD_DEMUX_PACKET) return 7;
        if(p.stream_id == 0xc0) continue;
        if(p.stream_id != 0xe0 || kosdec_sfd_private_mpeg_write_packet(s, &p, &used)
           || used != p.bytes) return 8;
    }
    fclose(f);
    printf("%s  %u of %u pictures, %zu skipped\n", path, n, expected,
           kosdec_sfd_private_mpeg_skipped_pictures(s));
    fflush(stdout);
    return !demux.mpeg2_b || n != expected || kosdec_sfd_private_mpeg_skipped_pictures(s);
}

int main(void) {
    const char *names[] = {"OPMV_US", "EDMV_A5", "EDMV_C5"};
    for(unsigned i = 0; i < 3; ++i) {
        char path[64];
        snprintf(path, sizeof(path), "Disc/MOVIE/%s.SFD", names[i]);
        int rc = decode(path, i ? 3600 : 3440);
        if(rc) {
            fprintf(stderr, "%s failed check %d\n", path, rc);
            return rc;
        }
    }
    return 0;
}
