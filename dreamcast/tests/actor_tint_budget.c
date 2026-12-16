/* Exercise the production reservation before card/effect capture. */
#include "../graphics/practice_world_frame.c"

static unsigned volatile checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
enum { K = 1024, OP = 768*K, FIELD = 80*K };
static _Alignas(32) uint8_t packets[OP+112*K+FIELD+64];
static dotr_practice_world_frame_t frame;
enum { BASE = 270944, PEAK = 415520 };
static _Alignas(32) uint8_t scratch[32*K+3*BASE];

#ifdef DOTR_DREAMCAST_BATTLE_WORLD
static unsigned drained, releases;
static int producer;
#ifdef DOTR_BATTLE_FLARE_OWNER
static int shot_status;
int dotr_practice_shot_retire(dotr_practice_model_shot_t *shot,bool close) {
    CHECK(shot==&frame.shot && !close && !releases);
    return shot_status;
}
#endif
int dotr_practice_tint_retire(dotr_practice_tint_t *t, bool close) {
    CHECK(!close && !releases);
    ++drained;
    return t==frame.actor_tint+1 ? producer : 0;
}
int dotr_battle_world_retire(dotr_battle_world_t *bank) {
    CHECK(bank==frame.battle);
    ++releases;
    return 0;
}
static void abort_wait(void) {
    static dotr_battle_world_t battle;
    frame.battle=&battle;
#ifdef DOTR_BATTLE_FLARE_OWNER
    shot_status=-EAGAIN;
    CHECK(retire_battle_inputs(&frame)==-EAGAIN && !drained && !releases);
    shot_status=0;
#endif
    frame.actors.count=2;
    producer=-EAGAIN;
    CHECK(retire_battle_inputs(&frame)==-EAGAIN && drained==2 && !releases);
    producer=-EIO;
    CHECK(retire_battle_inputs(&frame)==-EIO && drained==4 && !releases);
    producer=0;
    CHECK(!retire_battle_inputs(&frame) && drained==6 && releases==1);
    frame.ready=true;
    CHECK(!retire_battle_inputs(&frame) && drained==6 && releases==2);
}
#endif

static void ranges(void) {
    const dotr_practice_frame_buffers_t b = {
        .preview_cutout = {scratch,32*K},
        .actor_coverage = {{scratch+32*K,BASE},{scratch+32*K+BASE,BASE}},
        .tint = {scratch+32*K+2*BASE,BASE},
    };
    dotr_field_packet_buffer_t spans[2];
    for(unsigned i=0;i<2;++i) {
        frame.hud.visible = i & 1;
        actor_ranges(&frame, &b, spans);
        CHECK(spans[0].packets == scratch+(i&1 ? 32*K : 0));
        CHECK((uint8_t *)spans[0].packets+spans[0].capacity == spans[1].packets);
        CHECK((uint8_t *)spans[1].packets+spans[1].capacity ==
              scratch+sizeof scratch);
        if(!i) CHECK(spans[0].capacity+spans[1].capacity >= 2*PEAK);
    }
    frame.hud.visible = false;
}

static void arena_pair(void) {
    dotr_field_packet_buffer_t *s = frame.stage.spans;
    const unsigned split = 2*PEAK+64*K;
    s[DOTR_WORLD_OPAQUE] = (dotr_field_packet_buffer_t){packets,split,64*K};
    s[DOTR_WORLD_SORTED_WORLD] = (dotr_field_packet_buffer_t){packets+split,880*K-split,32};
    dotr_field_packet_buffer_t *field = &s[DOTR_WORLD_ORDERED_FIELD];
    *field = (dotr_field_packet_buffer_t){packets+880*K,FIELD,4096};
    frame.actors.count=2;
    frame.actors.layer[0].coverage.bytes=frame.actors.layer[1].coverage.bytes=PEAK;
    CHECK(!reserve_actor_tints(&frame));
    CHECK(field->bytes==4096+2*PEAK && field->capacity-field->bytes==FIELD-4096);
    CHECK((uint8_t *)field->packets+field->capacity==packets+960*K);
}

static void compact_sorted(void) {
    dotr_field_packet_buffer_t *spans = frame.stage.spans;
    dotr_field_packet_buffer_t *op = &spans[DOTR_WORLD_OPAQUE];
    dotr_field_packet_buffer_t *tr = &spans[DOTR_WORLD_SORTED_WORLD];
    dotr_field_packet_buffer_t *field = &spans[DOTR_WORLD_ORDERED_FIELD];
    *op = (dotr_field_packet_buffer_t){packets, OP-160*K, OP-161*K};
    *tr = (dotr_field_packet_buffer_t){packets+op->capacity, 160*K, 159*K};
    *field = (dotr_field_packet_buffer_t){packets+OP, FIELD, 4096};
    memset(packets, 0xa3, op->bytes);
    memset(tr->packets, 0xb4, tr->bytes);
    memset(field->packets, 0xc5, field->bytes);
    borrow_ordered_packets(spans);
    CHECK(op->capacity == op->bytes && tr->packets == packets+op->bytes);
    CHECK(field->packets == packets+OP-K && field->capacity == FIELD+K);
    CHECK(tr->capacity == 160*K && tr->bytes == 159*K);
    CHECK(packets[op->bytes-1] == 0xa3);
    for(unsigned i = 0; i < tr->bytes; ++i) CHECK(((uint8_t *)tr->packets)[i] == 0xb4);
    for(unsigned i = 0; i < field->bytes; ++i) CHECK(((uint8_t *)field->packets)[i] == 0xc5);
    borrow_ordered_packets(spans);
    CHECK(field->capacity == FIELD+K);
}

int dotr_practice_tint_prepare_actor(dotr_practice_tint_t *t,
    const dotr_practice_actor_layer_t *layer, void *p, size_t cap) {
    const dotr_field_packet_buffer_t *field = &frame.stage.spans[DOTR_WORLD_ORDERED_FIELD];
    size_t offset = field->bytes + (t == frame.actor_tint ? 0 : frame.actor_tint[0].bytes);
    CHECK(p == (uint8_t *)field->packets+offset && cap == field->capacity-offset);
    if(layer->coverage.bytes > cap)
        return -ENOSPC;
    t->bytes = layer->coverage.bytes;
    return !!t->bytes;
}

static void budget(unsigned field_size, unsigned used, unsigned prefix,
                   unsigned first, unsigned second, unsigned gap, int expected) {
    dotr_field_packet_buffer_t *spans = frame.stage.spans;
    dotr_field_packet_buffer_t *opaque = &spans[DOTR_WORLD_OPAQUE];
    dotr_field_packet_buffer_t *field = &spans[DOTR_WORLD_ORDERED_FIELD];
    *opaque = (dotr_field_packet_buffer_t){packets, OP, used};
    *field = (dotr_field_packet_buffer_t){packets+OP+gap, field_size, prefix};
    frame.actors.count = second ? 2 : 1;
    frame.actors.layer[0].coverage.bytes = first;
    frame.actors.layer[1].coverage.bytes = second;
    const unsigned end = OP+gap+field_size;
    packets[used-1] = 0x53;
    packets[end] = 0x99;
    for(unsigned i=0; i<prefix; ++i)
        packets[OP+gap+i] = (uint8_t)(i/32);
    CHECK(reserve_actor_tints(&frame) == expected);
    CHECK(frame.actor_offset == prefix && field->bytes == prefix + (expected ? 0 : first+second));
    CHECK((uint8_t *)field->packets + field->capacity == packets+end);
    CHECK(opaque->bytes == used && opaque->capacity + field->capacity == OP + field_size);
    CHECK(field->bytes <= field->capacity && opaque->bytes <= opaque->capacity);
    CHECK(packets[used-1] == 0x53 && packets[end] == 0x99);
    for(unsigned i=0; i<prefix; i+=32)
        CHECK(((uint8_t *)field->packets)[i] == (uint8_t)(i/32));
    if(!gap && first && !expected) {
        CHECK(field->packets == packets+used);
        const size_t reserved = field->bytes;
        borrow_ordered_packets(spans);
        CHECK(field->packets == packets+used && field->bytes == reserved);
    }
}

__attribute__((noinline)) void budget_result(void) { __asm__ volatile(""); }

int main(void) {
    ranges();
    /* All-visible bytes reported by check_starter_mesh.py for the eleven
     * opaque starters. Exercise each on either side with both list sizes. */
    static const unsigned sizes[] = {221760,197984,201632,209536,226240,202592,
                                     221248,221504,208096,231904,170688};
    for(unsigned size=64*K; size<=FIELD; size+=16*K) {
        for(unsigned i=0; i<sizeof(sizes)/sizeof(*sizes); ++i) {
            budget(size, 384*K, 256, sizes[i], 0, 0, 0);
            budget(size, 256*K, 256, 231904, sizes[i], 0, 0);
        }
        budget(size, 384*K, 4096, 6926*32, 0, 0, 0);
        budget(size, 256*K, 32, 256*K, 256*K, 0, 0);
        budget(size, OP-32, 2048, size-2048+32, 0, 0, 0);
        budget(size, OP-32, 2048, size-2048+64, 0, 0, -ENOSPC);
        budget(size, OP, size, 0, 0, 0, 0);
        budget(size, OP, size, 32, 0, 0, -ENOSPC);
        budget(size, 256*K, 64, 144*K, 0, 32, -ENOSPC);
        budget(size, 256*K, 64, 12*K, 256*K+32, 0, 0);
        budget(size, 64*K, 4096, PEAK, PEAK, 0, -ENOSPC);
    }
    arena_pair();
    compact_sorted();
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    abort_wait();
#endif
    budget_result();
    return errors != 0;
}
