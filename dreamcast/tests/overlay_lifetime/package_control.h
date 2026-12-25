/* Shared package read and load controls for the host ownership tests. */
#define main kos_sdk_overlay_test_main
#include "runtime_test.c"
#undef main

typedef struct {
    uint8_t *bytes;
    size_t size;
    ovl_expected_t expected;
} package_t;

static void read_package(package_t *p, const char *path, const char *member) {
    p->bytes = read_file(path, &p->size);
    assert(p->size <= UINT32_MAX);
    p->expected.package_bytes = (uint32_t)p->size;
    unsigned id;
    assert(sscanf(member, "%u", &id) == 1);
    p->expected.member_id = id;
}

static void try_load(ovl_slot_t *slot, const package_t *p, bool busy) {
    ovl_load_result_t result;

    image = p->bytes;
    image_bytes = p->size;
    int prior_opens = opens;
    int rc = ovl_load(slot, "/cd/member.dco", &p->expected, &result);
    if(busy) {
        assert(rc == -1 && errno == EBUSY && result.error == EBUSY);
        assert(!result.image_admitted && opens == prior_opens);
    }
    else {
        assert(rc == 0 && result.image_admitted && opens == prior_opens + 1);
    }
}
