#include "dotr/title_audio.h"

#include <dc/sound/stream.h>

#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define TITLE_SAMPLE_RATE 48000u
#define TITLE_CHANNELS 2u
#define BYTES_PER_FRAME 4u
#define STREAM_CHANNEL_BUFFER (64u * 1024u)

typedef struct title_pcm {
    FILE *file;
    uint8_t *buffer;
    uint32_t total_frames;
    uint32_t loop_start;
    uint32_t loop_end;
    uint32_t current_frame;
    snd_stream_hnd_t stream;
    bool stream_system_ready;
} title_pcm_t;

static title_pcm_t pcm = {
    .stream = SND_STREAM_INVALID
};

static uint32_t read_le32(const uint8_t *bytes) {
    return (uint32_t)bytes[0]
        | ((uint32_t)bytes[1] << 8)
        | ((uint32_t)bytes[2] << 16)
        | ((uint32_t)bytes[3] << 24);
}

static bool seek_to_frame(uint32_t frame) {
    long offset = 16L + (long)frame * BYTES_PER_FRAME;
    if(fseek(pcm.file, offset, SEEK_SET) != 0) {
        return false;
    }
    pcm.current_frame = frame;
    return true;
}

static void *stream_callback(snd_stream_hnd_t handle, int requested, int *received) {
    int produced_bytes = 0;
    (void)handle;

    while(produced_bytes + (int)BYTES_PER_FRAME <= requested) {
        uint32_t boundary = pcm.loop_end > pcm.loop_start
            ? pcm.loop_end
            : pcm.total_frames;

        if(pcm.current_frame >= boundary) {
            if(pcm.loop_end > pcm.loop_start && seek_to_frame(pcm.loop_start)) {
                continue;
            }
            break;
        }

        uint32_t available = boundary - pcm.current_frame;
        uint32_t wanted_frames = (uint32_t)(requested - produced_bytes) / BYTES_PER_FRAME;
        uint32_t count = wanted_frames < available ? wanted_frames : available;
        size_t actual = fread(
            pcm.buffer + produced_bytes,
            BYTES_PER_FRAME,
            count,
            pcm.file
        );

        produced_bytes += (int)(actual * BYTES_PER_FRAME);
        pcm.current_frame += (uint32_t)actual;

        if(actual != count) {
            break;
        }
    }

    *received = produced_bytes;
    return produced_bytes > 0 ? pcm.buffer : NULL;
}

bool title_audio_start(const char *path) {
    uint8_t header[16];
    uint32_t data_bytes;

    title_audio_stop();
    pcm.file = fopen(path, "rb");
    if(!pcm.file) {
        printf("Unable to open title BGM: %s\n", path);
        return false;
    }

    if(fread(header, sizeof(header), 1, pcm.file) != 1) {
        printf("Unable to read title BGM header.\n");
        title_audio_stop();
        return false;
    }

    data_bytes = read_le32(header + 0);
    pcm.total_frames = read_le32(header + 4);
    pcm.loop_start = read_le32(header + 8);
    pcm.loop_end = read_le32(header + 12);
    pcm.current_frame = 0;

    if(data_bytes != pcm.total_frames * BYTES_PER_FRAME
        || pcm.loop_start > pcm.loop_end
        || pcm.loop_end > pcm.total_frames) {
        printf("Invalid title BGM header.\n");
        title_audio_stop();
        return false;
    }

    pcm.buffer = memalign(32, STREAM_CHANNEL_BUFFER * TITLE_CHANNELS);
    if(!pcm.buffer) {
        title_audio_stop();
        return false;
    }

    if(snd_stream_init_ex(TITLE_CHANNELS, STREAM_CHANNEL_BUFFER) < 0) {
        printf("Unable to initialize AICA streaming.\n");
        title_audio_stop();
        return false;
    }
    pcm.stream_system_ready = true;

    pcm.stream = snd_stream_alloc(stream_callback, STREAM_CHANNEL_BUFFER);
    if(pcm.stream == SND_STREAM_INVALID) {
        printf("Unable to allocate title BGM stream.\n");
        title_audio_stop();
        return false;
    }

    snd_stream_volume(pcm.stream, 240);
    snd_stream_start(pcm.stream, TITLE_SAMPLE_RATE, 1);
    return true;
}

void title_audio_poll(void) {
    if(pcm.stream != SND_STREAM_INVALID) {
        snd_stream_poll(pcm.stream);
    }
}

void title_audio_stop(void) {
    if(pcm.stream != SND_STREAM_INVALID) {
        snd_stream_stop(pcm.stream);
        snd_stream_destroy(pcm.stream);
        pcm.stream = SND_STREAM_INVALID;
    }

    if(pcm.stream_system_ready) {
        snd_stream_shutdown();
        pcm.stream_system_ready = false;
    }

    if(pcm.file) {
        fclose(pcm.file);
        pcm.file = NULL;
    }

    free(pcm.buffer);
    pcm.buffer = NULL;
}
