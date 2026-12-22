/* Production game, bank, voice and movie entry points with controlled
 * SD/ARM/G2 and presentation boundaries. Target SH-4 instruction test. */
#include "common.h"
#include "dreamcast/sound_state.h"
#include <stdbool.h>
#include "dreamcast/bgm.h"
#include "dreamcast/movie.h"
#include "dreamcast/sfx_bank.h"
#include "dreamcast/sfx_device.h"
#include "dreamcast/sound_transition.h"
#include <dc/sound/playback.h>
#include <dc/spu.h>
#include <errno.h>
#ifdef DOTR_TEST_BANK_REUSE
#include <arch/timer.h>
#endif
#include <stdarg.h>

enum { IMAGE_BYTES=128, PAYLOAD_AT=96, PAYLOAD_BYTES=32 };
static u8 image[IMAGE_BYTES];
static _Alignas(32) u8 scratch[PAYLOAD_BYTES];
static struct dotr_device_sample metadata[5];
static spu_transfer_status_t dma_status;
static int dma, uploads, releases, drops, reserved, epoch, commands, stop_posts;
#ifdef DOTR_TEST_BANK_REUSE
static int writes, ram_frees;
static unsigned mock_mixer_ticks;
#endif
static int polls, consumed, playing, keep_key_on, stale, stop_timeout;
static unsigned expected_loop_start;
static int bgm, bgm_timeout, bgm_stops, suspended, bgm_ticks, starts;
static uint32_t start_token, command_token, operation;
static unsigned movie_error, films, graphics, inits;
static int init_failure, file_unavailable, file_attempts;
static volatile unsigned checks, failures;
static int target_errno;
s32 *g_SDValue, g_SDBuffer;
static int sound_queue_waiting(void) {
#ifdef DOTR_NATIVE_SOUND_STATE
    struct dotr_group_queue *q=&dotr_sound_state(g_SDValue)->banks;
    return q->write!=q->read;
#else
    return ((u8 *)g_SDValue)[0x20c4]!=((u8 *)g_SDValue)[0x20c5];
#endif
}
u8 soundState[12], D_002D0930[]="SDDIR", D_002B9090[]="env%05d.env";
char s_szReadPCMListAtFirst[]="PCM.LST";
static unsigned read_slot, read_member;
char *seGroupFileNames[]={"system/system0.grp", "card/card00.grp",
                        "m%03d/m%03d.grp", "m%03d/m%03d.grp"};

static void check(int result) { ++checks; failures+=!result; }
int *__errno(void) { return &target_errno; }

void *calloc(size_t n, size_t size) {
    check(n==5 && size==sizeof(metadata[0]));
    __builtin_memset(metadata,0,sizeof(metadata));
    return metadata;
}
void *aligned_alloc(size_t alignment,size_t bytes) { check(alignment==32 && bytes==sizeof scratch); return scratch; }
void free(void *p) { if(p && p!=scratch) ++releases; }
uint32_t snd_mem_malloc(size_t bytes) {
#ifdef DOTR_TEST_BANK_REUSE
    check(bytes==174816 && !uploads && !dma);
#else
    check(bytes==PAYLOAD_BYTES && !dma);
#endif
    ++uploads;
    return 0x30000;
}
void snd_mem_free(uint32_t address) {
    check(address==0x30000);
    ++releases;
#ifdef DOTR_TEST_BANK_REUSE
    ++ram_frees;
#endif
}
int dotr_sfx_meta_begin(struct dotr_sfx_read *r, unsigned slot, unsigned member) {
    check(slot==read_slot && member==read_member && !r->storage);
    r->storage=image;
    r->bytes=sizeof(image);
    return 1;
}
int dotr_sfx_meta_poll(struct dotr_sfx_read *r,const uint8_t *const *waves) {
    return dotr_sfx_bank_directory(&r->bank,r->storage,PAYLOAD_AT,r->bytes,waves);
}
void dotr_sfx_meta_close(struct dotr_sfx_read *r) {
    check(!dma);
    ++drops;
    *r=(struct dotr_sfx_read){0};
}
void *dotr_disc_submit(int fd,unsigned offset,void *dst,unsigned bytes) {
    check(!fd && offset==PAYLOAD_AT && dst==scratch && bytes==sizeof scratch);
    __builtin_memcpy(dst,image+offset,bytes); return scratch;
}
int dotr_disc_retire(void *req,unsigned bytes) {check(req==scratch && bytes==sizeof scratch);return 1;}
int dotr_disc_load_wave(int fd,unsigned file,unsigned off,unsigned n,unsigned *out) {
    (void)fd;(void)file;(void)off;(void)n;(void)out;check(0);return 0;
}

int spu_memload_async(uintptr_t dest, const void *src, size_t size,
    spu_transfer_method_t method, uint32_t timeout,
    void (*callback)(spu_transfer_request_t *, const spu_transfer_status_t *, void *),
    void *context, spu_transfer_request_t **out) {
    check(dest==0x30000 && src==scratch && size==PAYLOAD_BYTES &&
          method==SPU_TRANSFER_DMA && timeout && !callback && !context && !dma);
    dma=1;
#ifdef DOTR_TEST_BANK_REUSE
    ++writes;
#endif
    *out=(void *)&dma;
    return 0;
}
int spu_transfer_get_status(const spu_transfer_request_t *r, spu_transfer_status_t *status) {
    check(dma && (const void *)r==&dma);
    *status=dma_status;
    return 0;
}
int spu_transfer_destroy(spu_transfer_request_t *r) {
    check(dma && !dma_status.callback_pending && (void *)r==&dma);
    dma=0;
    return 0;
}

int snd_channel_config_init(snd_channel_config_t *config) {
    *config=(snd_channel_config_t){0};
    return 0;
}
int snd_channel_config_validate(const snd_channel_config_t *config) {
    check(config->sample_address==0x30000 && config->sample_count==56 &&
          config->format==(expected_loop_start ? SND_CHANNEL_SAMPLE_ADPCM_LOOP :
                                                 SND_CHANNEL_SAMPLE_ADPCM) &&
          config->loop_enabled && config->loop_start==expected_loop_start);
    return 0;
}
int snd_port_reserve(unsigned count, snd_port_t *port) {
    check(count==1 && !reserved);
    ++reserved;
    *port=1;
    return 0;
}
int snd_port_playback_attach(snd_port_t port) { check(port==1); return 0; }
int snd_port_close(snd_port_t port) { (void)port; check(0); return -1; }
static void post(snd_port_operation_t *op, snd_port_t port, uint32_t kind) {
    check(port==1 && !operation);
    operation=kind;
    *op=(snd_port_operation_t){port,7,++epoch};
    ++commands;
}
int snd_port_playback_start(snd_port_t port, const snd_channel_config_t *config,
    unsigned priority, snd_port_operation_t *op) {
    check(config->sample_address==0x30000 && !priority);
    ++starts;
    post(op,port,SND_OBSERVATION_START);
    return 1;
}
int snd_port_playback_stop(snd_port_t port, snd_port_operation_t *op) {
    ++stop_posts;
    post(op,port,SND_OBSERVATION_STOP);
    return 0;
}
int snd_port_playback_poll(const snd_port_operation_t *op, uint32_t timeout,
    snd_channel_observation_t *obs) {
    check(op->port==1 && op->token==(uint32_t)epoch && timeout && operation);
    ++polls;
    if(operation==SND_OBSERVATION_STOP && stop_timeout) {
        errno=ETIMEDOUT;
        return -1;
    }
    command_token=op->token;
    if(operation==SND_OBSERVATION_START) {
        start_token=command_token;
        playing=1;
    } else {
        playing=0;
    }
    *obs=(snd_channel_observation_t){
        .result=SND_OBSERVATION_APPLIED,
        .attribution_kind=SND_OBSERVATION_ATTR_MANAGED,
        .attribution_token=op->token
    };
    return 0;
}
int snd_port_playback_consume(const snd_port_operation_t *op, uint32_t timeout) {
    check(op->port==1 && op->token==(uint32_t)epoch && timeout && operation);
    ++consumed;
    operation=0;
    return 0;
}
int snd_port_playback_get_state(snd_port_t port, uint32_t timeout,
    snd_port_playback_state_t *state) {
    check(port==1 && start_token && timeout && !operation);
    *state=(snd_port_playback_state_t){
        .port=port, .session=7, .start_token=start_token+(unsigned)stale,
        .command_token=command_token, .state=playing?SND_PLAYBACK_ACTIVE:SND_PLAYBACK_STOPPED,
        .key_on=playing || keep_key_on
    };
    return 0;
}

#ifdef DOTR_TEST_BANK_REUSE
int snd_port_query(snd_port_t port,snd_port_info_t *info) {
    check(port==1);
    *info=(snd_port_info_t){.channel_count=1,.channels={0,-1}};
    return 0;
}
uint32_t g2_read_32(uintptr_t reg) {
    switch(reg) {
    case 0xa0702894: mock_mixer_ticks+=32; return mock_mixer_ticks&255u;
    case 0xa0700000: return 3u|(2u<<7)|(playing?0x4000u:0u);
    case 0xa0700004: return 0;
    case 0xa070000c: return 56;
    case 0xa0700014: return 31;
    default: check(0); return 0;
    }
}
timer_val_t __dreamcast_get_ticks(void) {
    return (timer_val_t){.secs=0,.ticks=mock_mixer_ticks*12500/44};
}
void thd_pass(void) {}
#endif

unsigned char *dotr_disc_env(const char *key) { (void)key; return (u8 *)"SOUND"; }
int snd_init(void) { ++inits; return init_failure ? -1 : 0; }
int snd_stream_init_ex(int channels,size_t buffer_size) {
    check(channels==2 && buffer_size==32768);
    return snd_init();
}
s32 SDFS_ReadToEEBlock(s32 file,s32 dst,s32 offset,s32 bytes) {
    check(file && !offset && bytes==4096);
    ++file_attempts;
    if(file_unavailable) return 0;
    __builtin_memset((void *)dst,0,bytes);
    return 1;
}
s32 SDFS_ReadToEE(s32 file,s32 dst,s32 offset,s32 bytes) {
    (void)file; (void)dst; (void)offset; (void)bytes; check(0); return -1;
}
s32 SDFS_IsUsingNow(void) { return 0; }
void dotr_bgm_source_level(int a,int b) { (void)a; (void)b; }
void dotr_bgm_fade(int step,int up) { (void)step; (void)up; }
void dotr_bgm_suspend(int pause) { suspended=pause; }
void dotr_bgm_vblank(int *work) { check(work==g_SDValue); ++bgm_ticks; }
int dotr_bgm_has_cue(int id) { return id == 7; }
void dotr_bgm_watch(int *work) { check(work==g_SDValue); }
int dotr_bgm_stop(void) {
    ++bgm_stops;
    if(bgm && bgm_timeout) { errno=ETIMEDOUT; return -1; }
    bgm=0;
    return 0;
}
s32 SzDuel_Xax2New(s32 n) {
    if(n==17) return 505;
    if(n==18) return 35;
    return n;
}
s32 RhFile_ExistFile(s32 name) { (void)name; return 0; }
void *func_00198948(void *dst,s32 value,u32 size) { return __builtin_memset(dst,value,size); }
s32 func_0019B648(char *dst,const char *fmt,...) {
    if(!__builtin_strcmp(fmt,"m%03d/m%03d.grp")) {
        va_list args;
        va_start(args,fmt);
        int first=va_arg(args,int), second=va_arg(args,int);
        va_end(args);
        check((first==17 || first==18) && second==first);
        __builtin_memcpy(dst,"m010/m010.grp",14);
        dst[3]=dst[8]='0'+first%10;
        return 13;
    }
    unsigned n=__builtin_strlen(fmt);
    __builtin_memcpy(dst,fmt,n+1);
    return n;
}
int printf(const char *fmt,...) { (void)fmt; check(0); return 0; }
s32 SDRPC_SendCommand(s32 cmd,...) { (void)cmd; check(0); return -1; }

int dotr_file_movie_enter(void) { return 0; }
void dotr_file_movie_leave(void) {}
s32 SzFile_DoRequestS(void) { check(0); return 0; }
s16 SzModel_GetModelNo(s32 index) { return index; }
#ifdef DOTR_TEST_SFX_ONLY
static const int expects_bgm_suspend=0;
#else
static const int expects_bgm_suspend=1;
#endif
s32 SzModel_Preset(s32 index,s32 kind,s32 number) {
    check(index==number && kind==-1 && suspended==expects_bgm_suspend);
    ++graphics;
    return 0;
}
s32 RhBase_FlipBuffer(void) { return 0; }
s32 sceGsSyncV(s32 mode) { check(!mode && suspended==expects_bgm_suspend); errno=EINTR; return 0; }
s32 sceGsSetDefDrawEnv(void *draw,s16 psm,s16 w,s16 h,s16 ztest,s16 zpsm) {
    (void)draw; (void)psm; (void)w; (void)h; (void)ztest; (void)zpsm; return 0;
}
s32 sceGsSetDefClear(void *clear,s16 ztest,s16 x,s16 y,s16 w,s16 h,
    u8 r,u8 g,u8 b,u8 a,u32 z) {
    (void)clear; (void)ztest; (void)x; (void)y; (void)w; (void)h;
    (void)r; (void)g; (void)b; (void)a; (void)z; return 0;
}
void dotr_submit_clear_packet(const void *packet,unsigned bytes) { check(packet && bytes && suspended==expects_bgm_suspend); }

int dotr_movie_play_id(enum dotr_movie_id id,int audio,int skip, bool use_indexed_decoder) {
    check(use_indexed_decoder);
    int tick=bgm_ticks;
    check(id==DOTR_MOVIE_OPENING && audio && skip && suspended==expects_bgm_suspend && !dma && !playing && !bgm &&
          dotr_sfx_device_ready(0,0));
    SzSound_VSync();
    check(tick==bgm_ticks);
    check(dotr_sound_movie_enter()==-1 && errno==EBUSY);
    ++films;
    if(movie_error) { errno=EIO; return -1; }
    return 0x20;
}

__attribute__((noinline)) int movie_barrier_result(void) { return failures!=0; }

static void init_image(void) {
    __builtin_memcpy(image,"SFB1",4);
    image[4]=IMAGE_BYTES;
    image[8]=5;
    image[12]=1;
    unsigned at=32+8*5;
    image[at]=PAYLOAD_AT;
    image[at+4]=28;
    image[at+8]=56;
    image[at+12]=expected_loop_start;
}

#if defined(DOTR_TEST_BANK_REUSE)
int main(void) {
    init_image();
    read_slot=2;
    read_member=505;
    SzSound_Init();
    check(SzSound_IsStandby() && SzSound_TransferSEGrp(2,17,0));
    SzSound_VSync();
    SzSound_VSync();
    dma_status=(spu_transfer_status_t){.state=SPU_TRANSFER_COMPLETE,
        .requested_bytes=PAYLOAD_BYTES,.completed_bytes=PAYLOAD_BYTES};
    SzSound_VSync();
    check(dotr_sfx_device_ready(2,17) && SzSound_PlaySE(2,4) && playing);

    /* The pending STOP owns its exact old loan, regardless of queue progress. */
    stop_timeout=1;
    check(SzSound_TransferSEGrp(2,18,0));
    SzSound_VSync();
    check(playing && writes==1 && !dma && !dotr_sfx_device_ready(2,18));
    check(SzSound_TransferSEGrp(2,17,0) && dotr_sfx_device_ready(2,17));
    stop_timeout=0;
    SzSound_VSync();
    check(!playing && SzSound_PlaySE(2,4) && playing);

    /* Once accepted, a short overwrite invalidates the old metadata. */
    read_member=35;
    check(SzSound_TransferSEGrp(2,18,0));
    SzSound_VSync();
    SzSound_VSync();
    check(dma && writes==2 && !dotr_sfx_device_ready(2,18));
    dma_status=(spu_transfer_status_t){.state=SPU_TRANSFER_ERROR,.result=EIO,
        .requested_bytes=PAYLOAD_BYTES,.completed_bytes=PAYLOAD_BYTES/2};
    SzSound_VSync();
    check(!dma && !dotr_sfx_device_ready(2,18) && !dotr_sfx_device_reselect(2,17,505));
    check(SzSound_TransferSEGrp(2,18,0));
    SzSound_VSync();
    SzSound_VSync();
    check(dma && writes==3 && !dotr_sfx_device_ready(2,18));
    dma_status=(spu_transfer_status_t){.state=SPU_TRANSFER_COMPLETE,
        .requested_bytes=PAYLOAD_BYTES,.completed_bytes=PAYLOAD_BYTES};
    SzSound_VSync();
    check(dotr_sfx_device_ready(2,18) && SzSound_PlaySE(2,4) && playing);

    /* A caller that cannot supply a managed receipt pins this generation. */
    struct dotr_device_sample sample;
    check(dotr_sfx_device_sample(2,18,4,&sample) && sample.address==0x30000);
    check(SzSound_TransferSEGrp(2,17,0));
    SzSound_VSync();
    check(!dma && uploads==1 && writes==3 && !ram_frees && !films &&
          !dotr_sfx_device_ready(2,17));
    check(SzSound_TransferSEGrp(2,18,0) && dotr_sfx_device_ready(2,18));
    return movie_barrier_result();
}
#elif defined(DOTR_TEST_BANK_RESELECT)
int main(void) {
    init_image();
    read_slot=2;
    read_member=505;
    SzSound_Init();
    check(SzSound_IsStandby() && SzSound_TransferSEGrp(2,17,0));
    SzSound_VSync();
    SzSound_VSync();
    check(dma && !dotr_sfx_device_reselect(2,17,505));
    dma_status=(spu_transfer_status_t){.state=SPU_TRANSFER_COMPLETE,
        .requested_bytes=PAYLOAD_BYTES,.completed_bytes=PAYLOAD_BYTES};
    SzSound_VSync();
    check(dotr_sfx_device_ready(2,17) && SzSound_PlaySE(2,4) && playing);

    /* B cannot replace the loaned A. Keep B's cue from using A's bytes. */
    check(SzSound_TransferSEGrp(2,18,0) && !playing);
    SzSound_VSync();
    check(!dotr_sfx_device_ready(2,18) && !dotr_sfx_device_ready(2,17) &&
          !SzSound_PlaySE(2,4));
    check(!dotr_sfx_device_reselect(2,17,506) &&
          !dotr_sfx_device_reselect(2,18,505));
    check(SzSound_TransferSEGrp(2,17,0) && dotr_sfx_device_ready(2,17));
    check(SzSound_PlaySE(2,4) && playing && starts==2);

    /* A forced reload cannot masquerade as an immutable-bank selection. */
    check(SzSound_TransferSEGrp(2,17,1));
    SzSound_VSync();
    check(!dotr_sfx_device_ready(2,17) && !SzSound_PlaySE(2,4));
    check(SzSound_TransferSEGrp(2,17,0) && SzSound_PlaySE(2,4) && starts==3);

    /* A behind a pending B still takes its place in the queue. */
    check(SzSound_TransferSEGrp(2,18,0) && SzSound_TransferSEGrp(2,17,0));
    SzSound_VSync();
    check(!dotr_sfx_device_ready(2,17) && !SzSound_PlaySE(2,4));
    SzSound_VSync();
    check(SzSound_TransferSEGrp(2,17,0) && dotr_sfx_device_ready(2,17));
    check(!dotr_sfx_device_clear() && !releases && drops==1 &&
          !dma && uploads==1 && reserved==1 && !films);
    return movie_barrier_result();
}
#elif defined(DOTR_TEST_SFX_ONLY)
int main(void) {
    u8 path[]="MOVIE/OPMV_US.AVI";
    expected_loop_start=28; /* Preserve the internal-loop format. */
    init_image();
    file_unavailable=1;
    init_failure=1;
    SzSound_Init();
    check(inits==1 && !file_attempts && !SzSound_IsStandby());
    init_failure=0;
    SzSound_Init();
    check(inits==2 && !file_attempts && SzSound_IsStandby() && g_SDValue[1]==4);
    SzSound_PlayBGM(7,1);
    check(!g_SDValue[0x79] && !g_SDValue[0x7f]); /* SFX-only guest uses the legacy layout. */
    SD_SuspendSoundSystem(1);
    SD_SuspendSoundSystem(0);

    check(SzSound_TransferSEGrp(0,0,0));
    check(!dotr_sfx_device_busy());
    SzSound_VSync();
    SzSound_VSync();
    check(dma && uploads==1);
    dma_status=(spu_transfer_status_t){.state=SPU_TRANSFER_COMPLETE,
        .requested_bytes=PAYLOAD_BYTES,.completed_bytes=PAYLOAD_BYTES,.callback_pending=1};
    SzSound_VSync();
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==EBUSY && !films && !graphics && !drops);
    dma_status.callback_pending=0;
    SzSound_VSync();
    check(drops==1 && !dma && SzSound_PlaySE(0,3) && playing);
    stop_timeout=1;
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==ETIMEDOUT &&
          playing && !films && !graphics && stop_posts==1);
    stop_timeout=0;
    check(SzGame_PlayMovie(path,1,1)==0x20 && films==1 && !playing && !operation);
    check(SzSound_IsStandby() && SzSound_PlaySE(0,4) && playing);
    check(SzSound_TransferSEGrp(1,0,0) && !dotr_sfx_device_busy());
    movie_error=1;
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==EIO && films==2 && !playing &&
          !dotr_sfx_device_busy() && sound_queue_waiting());
    check(SzSound_IsStandby() && SzSound_PlaySE(0,4) && playing);
    check(reserved==1 && starts==3 && stop_posts==2 && !file_attempts &&
          !bgm_stops && !releases && !operation && inits==2 && graphics==0);
    return movie_barrier_result();
}
#else
int main(void) {
    init_image();
    u8 path[]="MOVIE/OPMV_US.AVI";

    SzSound_Init();
    check(SzSound_IsStandby() && inits==1);
    bgm=1;
    check(SzSound_TransferSEGrp(0,0,0));
    check(!dotr_sfx_device_busy());
    SzSound_VSync();
    SzSound_VSync();
    check(dma && dotr_sfx_device_busy() && uploads==1);
    dma_status=(spu_transfer_status_t){.state=SPU_TRANSFER_COMPLETE,
        .requested_bytes=PAYLOAD_BYTES,.completed_bytes=PAYLOAD_BYTES,.callback_pending=1};
    SzSound_VSync();
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==EBUSY &&
          !films && !graphics && !bgm_stops && !drops && !releases);
    dma_status.callback_pending=0;
    SzSound_VSync();
    check(!dma && !dotr_sfx_device_busy() && drops==1);
    /* System cue 3 survives gameplay STOP ALL, but the movie must stop it. */
    check(SzSound_PlaySE(0,3) && playing && reserved==1);

    stop_timeout=1;
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==ETIMEDOUT &&
          playing && operation==SND_OBSERVATION_STOP && !bgm_stops && stop_posts==1);
    stop_timeout=0;
    keep_key_on=1;
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==EBUSY &&
          !operation && !bgm_stops && stop_posts==1);
    keep_key_on=0;
    stale=1;
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==ESTALE && !bgm_stops);
    stale=0;

    bgm_timeout=1;
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==ETIMEDOUT &&
          bgm && !suspended && !films && !graphics && !releases);
    bgm_timeout=0;
    check(SzGame_PlayMovie(path,1,1)==0x20 && films==1 && !suspended);
    check(SzSound_PlaySE(0,4) && playing && starts==2 && reserved==1);
    check(SzSound_TransferSEGrp(1,0,0) && !dotr_sfx_device_busy());
    movie_error=1;
    check(SzGame_PlayMovie(path,1,1)==-1 && errno==EIO && films==2 && !suspended &&
          !dotr_sfx_device_busy() && sound_queue_waiting());
    check(SzSound_IsStandby() && SzSound_PlaySE(0,4) && playing && starts==3);
    check(graphics==0 && uploads==1 && reserved==1 && drops==1 && !releases &&
          inits==1 && consumed==commands && polls==commands+1 && !operation);
    return movie_barrier_result();
}
#endif
