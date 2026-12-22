#include "battle_texture_plan.inc"

static volatile unsigned checks, errors, bindings;
static volatile uint32_t lookup_hash = UINT32_C(2166136261);
#define CHECK(test) do { ++checks; if(!(test)) ++errors; } while(0)
static void word(uint32_t value) {
    lookup_hash = (lookup_hash ^ value) * UINT32_C(16777619);
}
__attribute__((noinline)) void plan_result(void) { __asm__ volatile(""); }
int main(void) {
    const dotr_battle_texture_plan_t *p = &battle_texture_plan;
    CHECK(!dotr_battle_image_lookup(NULL,0,0));
    CHECK(!dotr_battle_image_lookup(p,683,0));
    CHECK(!dotr_battle_image_lookup(p,0,8));
    for(unsigned m=0;m<683;++m) for(unsigned s=0;s<8;++s) {
        const dotr_battle_image_t *i = dotr_battle_image_lookup(p,m,s);
        word(i!=NULL);
        if(!i) continue;
        ++bindings;
        word(m); word(s); word(i->width); word(i->height);
        word(i->authored_w); word(i->authored_h); word(i->uploaded_w); word(i->uploaded_h);
        word(i->sampler_w); word(i->sampler_h); word(i->format); word(i->index_base);
        CHECK(i->bands>0 && i->first_band+i->bands<=p->extent_count);
        if(i->first_band+i->bands>p->extent_count) continue;
        for(unsigned j=0;j<i->bands;++j) {
            const dotr_model_extent_t *e = &p->extents[i->first_band+j];
            word(e->offset); word(e->logical_bytes); word(e->stored_bytes);
            CHECK(e->stored_bytes<=32768 && e->stored_bytes>=e->logical_bytes);
            CHECK(e->offset<=p->package_bytes-e->stored_bytes);
        }
        if(i->format==DOTR_BTX_PAL8 && i->palette<p->extent_count) {
            word(p->extents[i->palette].offset);
            CHECK(p->extents[i->palette].logical_bytes==1024);
        } else CHECK(i->palette==UINT16_MAX && i->format!=DOTR_BTX_PAL8);
    }
    CHECK(bindings==p->binding_count);
    plan_result();
    return errors!=0;
}
