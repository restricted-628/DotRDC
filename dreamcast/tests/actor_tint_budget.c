/* Exercise the production reservation before card/effect capture. */
#include "../graphics/practice_world_frame.c"

static unsigned volatile checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
enum { K = 1024, OP = 768*K, FIELD = 80*K };
static _Alignas(32) uint8_t packets[OP+FIELD+64];
static dotr_practice_world_frame_t frame;
static dotr_practice_frame_buffer_t scratch = {packets, 256*K};

int dotr_practice_tint_prepare_actor(dotr_practice_tint_t *t,
    const dotr_practice_actor_layer_t *layer, void *p, size_t cap) {
    CHECK(p == scratch.packets && cap == scratch.capacity);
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
    CHECK(reserve_actor_tints(&frame, &scratch) == expected);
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
        budget(size, 256*K, 64, 12*K, 256*K+32, 0, -ENOSPC);
    }
    budget_result();
    return errors != 0;
}
