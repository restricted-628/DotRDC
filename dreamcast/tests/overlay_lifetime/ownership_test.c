/* C035-shaped cross-frame step pointer, using the real SDK slot runtime.
 * The SDK host fixture provides I/O and memory shims. Loaded bytes are data. */
#include "package_control.h"

typedef struct {
    uint64_t generation;
    uint64_t effect_epoch;
} step_ticket_t;

typedef struct {
    ovl_token_t token;
    ovl_entry_t saved_step;
    step_ticket_t ticket;
    bool accepting;
    bool in_call;
} step_owner_t;

typedef void (*host_step_t)(void *);

/* Fixture analogue of C035 init publishing a step into its work area.
 * The generated package entry stands in for that module-local address. */
static step_ticket_t arm(ovl_slot_t *slot, step_owner_t *owner) {
    ovl_view_t view;

    assert(!owner->saved_step && !owner->accepting && !owner->in_call);
    assert(owner->ticket.effect_epoch != UINT64_MAX);
    assert(ovl_acquire(slot, &owner->token, &view) == 0);
    owner->saved_step = view.entry;
    owner->ticket.generation = view.generation;
    ++owner->ticket.effect_epoch;
    owner->accepting = true;
    return owner->ticket;
}

/* Resident caller. Real integration must serialize admission, use and retirement
 * on its owner carrier, or establish its own interlock for other carriers. */
static int dispatch(step_owner_t *owner, step_ticket_t ticket,
                    host_step_t stand_in, void *arg) {
    if(!owner->accepting ||
       owner->ticket.generation != ticket.generation ||
       owner->ticket.effect_epoch != ticket.effect_epoch) {
        errno = ESTALE;
        return -1;
    }

    assert(owner->saved_step && !owner->in_call);
    owner->in_call = true;
    stand_in(arg);
    owner->in_call = false;
    return 0;
}

static int retire(ovl_slot_t *slot, step_owner_t *owner) {
    owner->accepting = false;
    if(owner->in_call) {
        errno = EBUSY;
        return -1;
    }

    assert(owner->saved_step);
    if(ovl_release(slot, &owner->token) < 0)
        return -1;

    owner->saved_step = NULL;
    return 0;
}

static void count_step(void *arg) {
    ++*(unsigned *)arg;
}

typedef struct {
    ovl_slot_t *slot;
    step_owner_t *owner;
    const package_t *replacement;
    unsigned calls;
} closing_step_t;

static void close_inside_step(void *arg) {
    closing_step_t *step = arg;

    ++step->calls;
    assert(retire(step->slot, step->owner) == -1 && errno == EBUSY);
    try_load(step->slot, step->replacement, true);
    assert(ovl_unload(step->slot) == -1 && errno == EBUSY);
}

static void expect_stale(step_owner_t *owner, step_ticket_t ticket) {
    unsigned calls = 0;
    assert(dispatch(owner, ticket, count_step, &calls) == -1 && errno == ESTALE);
    assert(calls == 0);
}

int main(int argc, char **argv) {
    assert(argc == 5);
    package_t a, b;
    read_package(&a, argv[1], argv[2]);
    read_package(&b, argv[3], argv[4]);
    assert(memcmp(a.expected.sha256, b.expected.sha256, 32) != 0);
    void *ram = mmap((void *)0x8c100000, 8192, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANON, -1, 0);
    assert(ram == (void *)0x8c100000); /* Hint only. */
    ovl_slot_options_t options = { .base = ram, .bytes = 8192 };
    ovl_slot_t *slot = NULL;
    step_owner_t owner = {0};
    unsigned ticks = 0;

    reset_io();
    assert(ovl_slot_create(&options, &slot) == 0);
    try_load(slot, &a, false);
    step_ticket_t first = arm(slot, &owner);
    ovl_entry_t address = owner.saved_step;

    /* Init has returned. The saved step is still reachable next frame. */
    assert(!owner.in_call);
    try_load(slot, &b, true);
    assert(ovl_unload(slot) == -1 && errno == EBUSY);
    assert(dispatch(&owner, first, count_step, &ticks) == 0 && ticks == 1);
    assert(!owner.in_call);
    try_load(slot, &b, true);

    /* Closing admission during a callback still leaves its return live. */
    closing_step_t closing = { slot, &owner, &b, 0 };
    assert(dispatch(&owner, first, close_inside_step, &closing) == 0);
    assert(closing.calls == 1 && !owner.in_call);
    expect_stale(&owner, first);
    try_load(slot, &b, true);
    assert(retire(slot, &owner) == 0);

    /* Reusing the effect work record on the same image needs an epoch check. */
    step_ticket_t same_image = arm(slot, &owner);
    assert(same_image.generation == first.generation && owner.saved_step == address);
    assert(same_image.effect_epoch != first.effect_epoch);
    expect_stale(&owner, first);
    assert(dispatch(&owner, same_image, count_step, &ticks) == 0 && ticks == 2);
    assert(retire(slot, &owner) == 0);

    /* Only now may another package replace A. B and the next A use one address. */
    try_load(slot, &b, false);
    step_ticket_t other = arm(slot, &owner);
    assert(other.generation == first.generation + 1 && owner.saved_step == address);
    expect_stale(&owner, same_image);
    step_ticket_t wrong_image = { .generation = same_image.generation,
                                 .effect_epoch = other.effect_epoch };
    expect_stale(&owner, wrong_image);
    assert(dispatch(&owner, other, count_step, &ticks) == 0 && ticks == 3);
    assert(retire(slot, &owner) == 0);

    try_load(slot, &a, false);
    step_ticket_t reloaded = arm(slot, &owner);
    assert(reloaded.generation == first.generation + 2 && owner.saved_step == address);
    expect_stale(&owner, first);
    expect_stale(&owner, other);
    assert(dispatch(&owner, reloaded, count_step, &ticks) == 0 && ticks == 4);
    assert(retire(slot, &owner) == 0);
    assert(ovl_unload(slot) == 0 && ovl_slot_destroy(slot) == 0);
    assert(opens == 3 && closes == 3);
    assert(munmap(ram, 8192) == 0);
    free(a.bytes);
    free(b.bytes);

    printf("PASS C035 ownership: between-frame EBUSY, callback-return EBUSY, "
           "safe A/B/A, stale generation and effect epoch (host owner=%zu ticket=%zu)\n",
           sizeof(owner), sizeof(first));
    return 0;
}
