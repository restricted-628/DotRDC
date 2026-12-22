/* Replay only the 685 SFB2 directories in SH sim. Use the production
 * plan_samples, including long-source allocation, without a fake wave DMA. */
#include "../platform/kos_sfx.c"

volatile unsigned banks, cues, samples, long_samples, peak, failures;
__attribute__((noinline)) int catalogue_result(void) { return failures != 0; }

int main(void) {
    const uint8_t *p=(const uint8_t *)0x500000;
    for(;banks<685;++banks) {
        memset(&transfer,0,sizeof transfer);
        transfer.slot=banks<2 ? banks : 2+(banks&1);
        transfer.bank.member=banks<2 ? 0 : banks-2;
        transfer.bank.group=transfer.bank.member;
        unsigned size=*(const uint32_t *)(p+4);
        unsigned n=dotr_sfx_directory_size(p,size);
        struct dotr_sfx_bank *bank=&transfer.read.bank;
        int valid;
#ifdef DOTR_DC_SHARED_MONSTER_SFX
        if(banks>=2) {
            n=DOTR_SFX_SECTOR;
            valid=dotr_sfx_pool_directory(bank,p,size,banks-2,transfer.waves);
            if(dotr_sfx_pool_directory(bank,p,size,banks-1,transfer.waves) ||
               dotr_sfx_pool_directory(bank,p,size-2048,banks-2,transfer.waves)) ++failures;
        } else
#endif
            valid=n && dotr_sfx_bank_directory(bank,p,n,size,transfer.waves);
        if(!valid || !plan_samples()) {
            ++failures;
            break;
        }
        if(transfer.slot>=2) {
            unsigned bytes=transfer.bytes+transfer.source_plan.ring_bytes;
            if(bytes>peak) peak=bytes;
            if(bytes>MONSTER_ARENA_BYTES) ++failures;
        }
        for(unsigned i=0;i<bank->samples;++i) {
            if(transfer.spans[i].dest==UINT32_MAX) {
                if(!transfer.software[i]) ++failures;
                ++long_samples;
            }
        }
        for(unsigned i=0;i<bank->cues;++i) {
            struct dotr_sfx_cue c;
            if(!dotr_sfx_bank_cue(bank,i,&c) ||
               (c.frames>65534)!=(transfer.spans[c.sample].dest==UINT32_MAX))
                ++failures;
        }
        cues+=bank->cues;
        samples+=bank->samples;
        p+=n;
    }
    return catalogue_result();
}
