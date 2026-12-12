/* Real loose completion, queue targets and RH2 bind. The transport records
 * requests, and no motion parser, mesh binder or device is required. */
#include "common.h"
#include "dreamcast/file_disc.h"

static _Alignas(16) u8 slot[0x210];
static _Alignas(16) u32 body[32 + 4 + 65 * 4];
static _Alignas(16) u32 image[36];
static int targets[65], effects[9], freed, grouped, bound, queued;
volatile unsigned cases, failures;
#define CHECK(x) do { ++cases; if (!(x)) ++failures; } while (0)

s32 RhModel_BindAddress(void *p) { CHECK(p==body); ++bound; return 1; }
void model_noop(void) { CHECK(0); }
s32 model_clean(s32 index) { CHECK(index==30); return 1; }
s32 model_free_motion(s32 index, s32 motion) { CHECK(index==30 && (unsigned)motion<8); return 1; }
void SzMem_Free(s32 ptr) { CHECK(ptr==(s32)image || ptr==(s32)body); ++freed; }
s32 SzFile_EntryGroup(s32 group,s32 cb) { CHECK(group==30 && cb); ++grouped; return 1; }

void *dotr_file_queue_model(const char *path,int owner,void *dst,int cap,int off,
                            int bytes,dotr_file_owned_complete_t cb,int arg) {
    int k=queued++;
    CHECK(owner==30 && !dst && cap==-1 && off==0 && bytes==-1);
    if (k<130) {
        int i=k/2;
        CHECK(arg==(s32)(body+36+i*4));
        CHECK(cb==(k%2 ? lSzModel_LoadTexAnimFileCB : lSzModel_LoadTextureFileCB));
        const char *short_name=k%2 ? "m007/body.anm" : "m007/body.rh2";
        const char *full_name=k%2 ? "m007/abcdefghijklmnop.anm" : "m007/abcdefghijklmnop.rh2";
        CHECK(!__builtin_strcmp(path,i==64 ? full_name : short_name));
        targets[i]=arg;
    } else if (k<138) {
        char expected[]="m007/m007a.nab";
        expected[9]+=k-130;
        CHECK(!__builtin_strcmp(path,expected) && cb==lSzModel_LoadMotionCB);
        CHECK(arg==(30<<8)+(k-130));
    } else if (k<147) {
        char expected[]="m007/TEX/B007_0.rh2";
        expected[14]+=k-139;
        CHECK(!__builtin_strcmp(path,k==138 ? "m007/TEX/M007.rh2" : expected));
        CHECK(cb==lSzModel_LoadEffectTextureFileCB && arg==(s32)(slot+0x140+4*(k-138)));
        effects[k-138]=arg;
    } else CHECK(0);
    return slot;
}

__attribute__((noinline)) void sidecars_result(void) { __asm__ volatile(""); }
int main(void) {
    modelSlots[30]=(void *)slot;
    slot[0x1f3]=5;
    *(s16 *)(slot+0x1f4)=7;
    u32 req[9]={0,0,sizeof(body),0x80000000u,sizeof(body),(u32)body,0,30};
    body[0]=0x304852; body[14]=128; body[15]=sizeof(body)-128; body[32]=65;
    for (unsigned i=0;i<65;++i)
        __builtin_memcpy(body+36+4*i,i==64 ? "abcdefghijklmnop" : "body",i==64 ? 16 : 5);
    --req[4];
    lSzModel_LoadModelCB(req,1);
    CHECK(!req[5] && freed==1 && !queued && !bound && !grouped);
    ++req[4]; req[5]=(u32)body; ++body[32];
    lSzModel_LoadModelCB(req,1);
    CHECK(!req[5] && freed==2 && !queued && !bound && !grouped);
    --body[32]; req[5]=(u32)body;
    lSzModel_LoadModelCB(req,1);
    CHECK(queued==147 && grouped==1 && bound==1);

    /* Delayed, out-of-order completions across both old six-bit boundaries. */
    image[0]=0x324852; image[2]=sizeof(image); image[4]=96; image[22]=1;
    unsigned indices[]={64,32,31,63,0};
    req[2]=req[4]=sizeof(image);
    for (unsigned i=0;i<5;++i) {
        unsigned n=indices[i];
        image[3]=0; image[25]=64;
        req[5]=(u32)image; req[7]=targets[n];
        lSzModel_LoadTextureFileCB(req,1);
        CHECK(body[36+n*4]==(u32)image && image[3]==(u32)image && image[25]==(u32)image+64);
    }
    CHECK(!body[40] && !body[36+33*4] && body[32]==65 && freed==2);
    req[7]=effects[8]; image[3]=0; image[25]=sizeof(image);
    lSzModel_LoadEffectTextureFileCB(req,0);
    CHECK(freed==2 && req[5]==(u32)image && !*(u32 *)effects[8]);
    lSzModel_LoadEffectTextureFileCB(req,1);
    CHECK(freed==3 && !req[5] && !image[3] && !*(u32 *)effects[8]);
    req[5]=(u32)image; image[25]=64; --req[4]; req[3]=0;
    lSzModel_LoadEffectTextureFileCB(req,1);
    CHECK(freed==3 && !image[3] && !*(u32 *)effects[8]);
    ++req[4];
    lSzModel_LoadEffectTextureFileCB(req,1);
    CHECK(*(u32 *)effects[8]==(u32)image && image[3]==(u32)image && !*(u32 *)effects[7]);
    /* Failed requests belong to the queue, including an unloaded model.
     * A successful stale response instead belongs to this callback. */
    req[3]=0x80000000u; req[7]=30;
    *(u32 *)(slot+0x138)=0;
    lSzModel_LoadCameraCB(req,0);
    CHECK(freed==3 && req[5]==(u32)image);
    lSzModel_LoadCameraCB(req,1);
    CHECK(freed==4 && !req[5]);
    req[5]=(u32)image; req[7]=29;
    lSzModel_LoadCameraCB(req,1);
    CHECK(freed==5 && !req[5]);
    req[5]=(u32)image; req[7]=30; req[4]=13;
    *(u32 *)(slot+0x138)=(u32)body;
    lSzModel_LoadCameraCB(req,1);
    CHECK(freed==6 && !req[5] && !*(u32 *)(slot+0x16c));
    req[5]=(u32)image; req[4]=sizeof(image); image[3]=27;
    body[1]=0x180000;
    lSzModel_LoadCameraCB(req,1);
    CHECK(*(u32 *)(slot+0x16c)==(u32)image && body[1]==0x100000);
    CHECK(*(u16 *)(slot+0x202)==26 && *(u16 *)(slot+0x204)==26);
    req[7]|=0x80;
    lSzModel_LoadCameraCB(req,1);
    CHECK(*(u32 *)(slot+0x170)==(u32)image && !body[1] && freed==6);
    sidecars_result();
    return failures!=0;
}
