"""Exercise the production movie bridge with delayed, single-owner receipts."""
from pathlib import Path
import os
import subprocess
import tempfile

here = Path(__file__).resolve().parent
root = here.parents[2]
headers = {
    "kos.h": """#include <stdint.h>
void arch_panic(const char *) __attribute__((noreturn));
uint64_t timer_ms_gettime64(void); void thd_pass(void);""",
    "kos/fiber.h": """#include <stddef.h>
typedef struct fiber kfiber_t;
kfiber_t *fiber_attach(void), *fiber_current(void);
kfiber_t *fiber_create(void *, size_t, void (*)(void *), void *);
int fiber_switch(kfiber_t *), fiber_destroy(kfiber_t *);""",
    "kosdec/sfd_system.h": """struct kosdec_sfd_playback; struct kosdec_sfd_system;
int kosdec_sfd_system_service_playback(struct kosdec_sfd_system *, struct kosdec_sfd_playback *);""",
    "kosdec/sfd_mpeg.h": """struct kosdec_sfd_mpeg_stream; struct kosdec_sfd_mpeg_frame {int id;};
enum kosdec_sfd_mpeg_stream_result {FRAME, KOSDEC_SFD_MPEG_STREAM_INVALID};""",
    "kosdec/sfd_audio_stream.h": "struct kosdec_sfd_audio_stream;",
    "kos/fiber_service.h": """struct fiber_service;
int fiber_service_yield(struct fiber_service *);""",
    "mpeg_internal.h": """struct sfd_checkpoint { void (*run)(void *); void *context; };
enum kosdec_sfd_mpeg_stream_result sfd_mpeg_pull_checked(struct kosdec_sfd_mpeg_stream *,
    struct kosdec_sfd_mpeg_frame *, const struct sfd_checkpoint *);
enum kosdec_sfd_mpeg_stream_result kosdec_sfd_mpeg_stream_pull(struct kosdec_sfd_mpeg_stream *,
    struct kosdec_sfd_mpeg_frame *);""",
    "malloc.h": """#include <stdlib.h>
static inline void *memalign(size_t a, size_t n) {
    void *p; return posix_memalign(&p,a,n) ? NULL : p;
}""",
}
with tempfile.TemporaryDirectory() as temp:
    out = Path(temp)
    for name, body in headers.items():
        path = out/name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("#pragma once\n" + body + "\n")
    for flags in ([], ["-DDOTR_SFD_CHECKED_PULL"]):
        subprocess.run([os.environ.get("CC", "cc"), "-std=c17", "-D_XOPEN_SOURCE=600", *flags,
                    "-Wall", "-Wextra", "-Werror", "-Wno-deprecated-declarations",
                    "-I"+str(out), "-I"+str(root/"include"), str(here/"control.c"),
                    str(root/"dreamcast/platform/kos_movie_workers.c"), "-o", str(out/"test")], check=True)
        subprocess.run([out/"test"], check=True)
