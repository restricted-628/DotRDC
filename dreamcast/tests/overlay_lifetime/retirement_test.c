/* Reuse the sealed SDK package/device control. The executable bytes stand
 * in for loaded image parts. Only resident test thunks execute on the host. */
#include "package_control.h"
#include "../../effects/resident_effect_owner.h"

typedef struct {
    ovl_slot_t *slot;
    ovl_token_t token;
    ovl_view_t view;
    uint32_t member;
    bool release_ready;
    unsigned releases;
} loader_t;

static int acquire(void *context, uint32_t member, dotr_effect_image_t *image) {
    loader_t *loader = context;
    if(member != loader->member)
        return -EAGAIN;
    if(ovl_acquire(loader->slot, &loader->token, &loader->view) < 0)
        return -errno;
    *image = (dotr_effect_image_t){loader, loader->view.generation};
    return 0;
}

static int release(void *context, const dotr_effect_image_t *image) {
    loader_t *loader = context;
    assert(image->loan == loader && image->generation == loader->view.generation);
    if(!loader->release_ready)
        return -EAGAIN;
    if(ovl_release(loader->slot, &loader->token) < 0)
        return -errno;
    ++loader->releases;
    return 0;
}

typedef struct {
    const dotr_effect_provider_t *provider;
    const package_t *replacement;
    dotr_effect_ticket_t ticket;
    unsigned calls;
    unsigned completions;
    unsigned *original_work;
} run_t;

static int step(void *work, const dotr_effect_image_t *image, void *context, int32_t *result) {
    run_t *run = context;
    loader_t *loader = image->loan;
    assert(work == run->original_work && image->generation == run->ticket.image_generation);
    ++run->calls;
    if(run->calls == 2) {
        assert(dotr_effect_owner_close(run->ticket) == -EAGAIN);
        assert(!run->completions && !loader->releases);
        try_load(loader->slot, run->replacement, true);
        assert(ovl_unload(loader->slot) == -1 && errno == EBUSY);
    }
    *result = 2;
    return 0;
}

static void finish(void *work, const dotr_effect_image_t *image, void *context) {
    run_t *run = context;
    loader_t *loader = image->loan;
    assert(work == run->original_work && image->generation == run->ticket.image_generation);
    assert(*run->original_work == 35);
    assert(++run->completions == 1);
    assert(dotr_effect_owner_close(run->ticket) == -EAGAIN);
    dotr_effect_ticket_t nested = {0};
    assert(dotr_effect_owner_begin(run->ticket.owner, run->provider, loader->member,
        work, &nested) == -EBUSY);
    assert(!nested.owner);
    try_load(loader->slot, run->replacement, true);
}

int main(int argc, char **argv) {
    assert(argc == 5);
    package_t a, b;
    read_package(&a, argv[1], argv[2]);
    read_package(&b, argv[3], argv[4]);
    void *ram = mmap((void *)0x8c100000, 8192, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANON, -1, 0);
    assert(ram == (void *)0x8c100000);
    ovl_slot_options_t options = {.base = ram, .bytes = 8192};
    loader_t loader = {.member = 400};
    dotr_effect_provider_t provider = {acquire, release, &loader};
    dotr_effect_owner_t owner = {0};
    unsigned work = 35;
    run_t run = {.provider = &provider, .replacement = &b, .original_work = &work};
    int32_t result;

    reset_io();
    assert(ovl_slot_create(&options, &loader.slot) == 0);
    try_load(loader.slot, &a, false);
    assert(dotr_effect_owner_begin(&owner, &provider, 401, &work, &run.ticket) == -EAGAIN);
    assert(!run.ticket.owner);
    assert(dotr_effect_owner_begin(&owner, &provider, 400, &work, &run.ticket) == 0);
    dotr_effect_ticket_t first = run.ticket;
    ovl_entry_t fixed_entry = loader.view.entry;
    try_load(loader.slot, &b, true);
    assert(dotr_effect_owner_invoke(first, step, &run, &result) == 0 && result == 2);
    assert(dotr_effect_owner_publish(first, finish, &run) == 0);
    assert(dotr_effect_owner_publish(first, finish, &run) == -EBUSY);
    try_load(loader.slot, &b, true);
    assert(dotr_effect_owner_invoke(first, step, &run, &result) == 0 && run.calls == 2 && result == 2);
    assert(dotr_effect_owner_invoke(first, step, &run, &result) == -ESTALE);
    assert(dotr_effect_owner_close(first) == -EAGAIN && run.completions == 1);
    try_load(loader.slot, &b, true);
    loader.release_ready = true;
    assert(dotr_effect_owner_close(first) == 0 && run.completions == 1 && loader.releases == 1);
    assert(dotr_effect_owner_close(first) == -ESTALE);

    assert(dotr_effect_owner_begin(&owner, &provider, 400, &work, &run.ticket) == 0);
    assert(run.ticket.epoch != first.epoch && run.ticket.image_generation == first.image_generation);
    assert(dotr_effect_owner_invoke(first, step, &run, &result) == -ESTALE);
    assert(dotr_effect_owner_close(run.ticket) == 0);

    const uint32_t replay_members[] = {401, 400};
    const package_t *replay_packages[] = {&b, &a};
    for(unsigned i = 0; i < 2; ++i) {
        loader.member = replay_members[i];
        try_load(loader.slot, replay_packages[i], false);
        dotr_effect_ticket_t retired = run.ticket;
        assert(dotr_effect_owner_begin(&owner, &provider, loader.member, &work, &run.ticket) == 0);
        assert(loader.view.entry == fixed_entry);
        assert(run.ticket.image_generation != retired.image_generation);
        assert(dotr_effect_owner_close(retired) == -ESTALE);
        dotr_effect_ticket_t wrong_image = run.ticket;
        wrong_image.image_generation = retired.image_generation;
        assert(dotr_effect_owner_invoke(wrong_image, step, &run, &result) == -ESTALE);
        assert(dotr_effect_owner_invoke(run.ticket, step, &run, &result) == 0 && result == 2);
        assert(dotr_effect_owner_publish(run.ticket, NULL, NULL) == 0);
        assert(dotr_effect_owner_close(run.ticket) == 0);
    }

    /* Failed initialization can abandon the loan without arming game cleanup. */
    assert(dotr_effect_owner_begin(&owner, &provider, 400, &work, &run.ticket) == 0);
    assert(dotr_effect_owner_close(run.ticket) == 0);
    assert(dotr_effect_owner_publish(run.ticket, finish, &run) == -ESTALE);
    assert(run.calls == 4 && run.completions == 1 && loader.releases == 5);
    assert(ovl_unload(loader.slot) == 0 && ovl_slot_destroy(loader.slot) == 0);
    assert(munmap(ram, 8192) == 0);
    free(a.bytes);
    free(b.bytes);
    printf("PASS real SDK loans, nested one-shot completion, deferred release, same-image epoch and same-address A/B/A\n");
    return 0;
}
