/* SH-4: real SzBattle, queue, directory and libAFS. Device, heap and light
 * setters are controlled. Compare against original resident offsets, not AFS. */
#include "common.h"
#include "dreamcast/data_afs.h"
#include "dreamcast/file_disc.h"

extern const u8 archive[26624], tracks[24576];
extern s32 stageCameraOffsets[];
const struct dotr_disc_file dotr_disc_files[97] = {0};
volatile unsigned checks, errors, first;
#define CHECK(x) do { ++checks; if (!(x)) { ++errors; if (!first) first = __LINE__; } } while (0)
static _Alignas(32) u8 prefix[2048], data[4096];
static char names[2][32];
static int live, busy, bad_size, bad_header, fail, submitted, prefix_live;

void *__wrap_aligned_alloc(unsigned a, unsigned n) {
    CHECK(!prefix_live && a == 32 && n == sizeof prefix);
    prefix_live = 1;
    return prefix;
}
void __wrap_free(void *p) { CHECK(prefix_live && p == prefix); prefix_live = 0; }
int dotr_disc_read_prefix(const char *path, unsigned total, void *dst, unsigned n) {
    CHECK(!__builtin_strcmp(path,"DATA/STAGECAM.AFS") && total == sizeof archive && n == 2048);
    __builtin_memcpy(dst, archive, n);
    if (bad_header) ((u8 *)dst)[12] ^= 1;
    return 1;
}
char *SzMem_StrDup(char *s) {
    for (int i=0;i<2;++i) if (!names[i][0]) return __builtin_strcpy(names[i],s);
    return NULL;
}
s32 SzMem_Alloc(s32 n) { CHECK(0); return 0; }
void *memalign(unsigned a,unsigned n) {
    CHECK(!live && a == 32 && (n == 2048 || n == 4096));
    live = 1;
    return data;
}
void SzMem_Free(s32 p) {
    if (p == (s32)data) { CHECK(live && !busy); live=0; }
    else { CHECK(p==(s32)names[0] || p==(s32)names[1]); *(char *)p=0; }
}
s8 *RhMem_FillMemory(s8 *p,s8 v,s32 n) { return __builtin_memset(p,v,n); }
int dotr_disc_open(const char *n) { CHECK(!__builtin_strcmp(n,"DATA/STAGECAM.AFS")); return 7; }
int dotr_disc_size(int fd) { return sizeof archive - bad_size; }
void dotr_disc_close(int fd) { CHECK(fd == 7 && !busy); }
int dotr_asset_open(const char *n) { return dotr_disc_open(n); }
void dotr_asset_release(int fd, int success) { (void)success; dotr_disc_close(fd); }
void *dotr_disc_submit(int fd,unsigned off,void *dst,unsigned n) {
    CHECK(fd==7 && dst==data && !busy && live && !(off%2048));
    if (n > sizeof data || off > sizeof archive - n) return NULL;
    __builtin_memcpy(dst, archive+off, n);
    ++submitted;
    busy=2;
    return dst;
}
int dotr_disc_retire(void *r,unsigned n) {
    CHECK(busy && r==data && live);
    if (--busy) return 0;
    return fail ? -1 : 1;
}
unsigned dotr_disc_time_us(void) { return 0; }
void thd_pass(void) {}

#define LIGHT(name) void SzEffect_Set##name##ForBattle(s32 x) {} void SzEffect_Set##name##ForMonster(s32 x) {}
LIGHT(FogColor)
LIGHT(FogParamY)
LIGHT(FogParamZ)
LIGHT(PointLight)
LIGHT(StraightLight)
LIGHT(Intensity)
LIGHT(BlackOut)
s32 SzModel_SetDrawFlag(s32 i,s32 on) { return 0; }
s32 SzModel_SetFogFlag(s32 i,s64 on) { return 0; }
s32 SzModel_SetIntensity(s32 i,f32 *v) { return 0; }
s32 SzView_SetStraightLight(s32 v,s32 s,s32 x) { return 0; }

static void drain(int stage) {
    for (int i=0;i<32 && SzFile_InqRequest(-1);++i) SzFile_DoRequestS();
    CHECK(!SzFile_InqRequest(-1) && !busy && !names[0][0] && !names[1][0]);
    if (stage < 0) { CHECK(!SzBattle_InqCamera() && !live); return; }
    unsigned start=stageCameraOffsets[stage], bytes=stageCameraOffsets[stage+1]-start;
    CHECK(SzBattle_InqCamera()==(s32)data && live);
    CHECK(!__builtin_memcmp(data,tracks+start,bytes));
}
__attribute__((noinline)) void camera_result(void) { __asm__ volatile("nop"); }
int main(void) {
    SzFile_Init();
    SzBattle_Initialize();
    bad_header=1;
    CHECK(dotr_data_afs_mount()<0 && !prefix_live);
    SzBattle_Init(0);
    CHECK(!SzFile_InqRequest(-1));
    bad_header=0;
    CHECK(!dotr_data_afs_mount() && !prefix_live);
    for (int i=0;i<10;++i) {
        SzBattle_Init(i);
        CHECK(!SzBattle_InqCamera() && SzFile_InqRequest(0x400));
        drain(i);
    }
    SzBattle_Init(-1); SzBattle_Init(10);
    CHECK(submitted==10 && !SzFile_InqRequest(-1));
    drain(9);
    SzBattle_Init(2); SzFile_DoRequestS(); CHECK(busy);
    SzBattle_Init(4); drain(4);
    SzBattle_Init(1); SzBattle_Initialize(); drain(-1);
    int before=submitted;
    bad_size=1;
    SzBattle_Init(3); drain(-1);
    CHECK(submitted==before);
    bad_size=0; fail=1;
    SzBattle_Init(1); drain(-1);
    CHECK(submitted==before+1);
    fail=0;
    SzBattle_Init(0); drain(0);
    SzBattle_Initialize(); CHECK(!live);
    camera_result();
    return !!errors;
}
