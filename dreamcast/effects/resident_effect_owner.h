#ifndef DOTR_RESIDENT_EFFECT_OWNER_H
#define DOTR_RESIDENT_EFFECT_OWNER_H

#include <stdint.h>

/* The resident wrapper supplies an opaque, stable executable loan. A failed
 * acquire transfers no custody; a failed release keeps the same loan live.
 * Provider operations return zero or a negative errno value. */
typedef struct {
    void *loan;
    uint64_t generation;
} dotr_effect_image_t;

typedef struct {
    int (*acquire)(void *context, uint32_t member, dotr_effect_image_t *image);
    int (*release)(void *context, const dotr_effect_image_t *image);
    void *context;
} dotr_effect_provider_t;

typedef int (*dotr_effect_call_t)(void *work, const dotr_effect_image_t *image,
                                  void *context, int32_t *game_result);
typedef void (*dotr_effect_completion_t)(void *work, const dotr_effect_image_t *image,
                                         void *context);

/* The game owns these records on its scene thread, at stable addresses.
 * Zero-initialize once and preserve epoch across clears and scene resets. */
typedef struct dotr_effect_owner {
    dotr_effect_image_t image;
    const dotr_effect_provider_t *provider;
    void *work;
    dotr_effect_completion_t complete;
    void *completion_context;
    uint64_t epoch;
    unsigned active_calls;
    unsigned state;
} dotr_effect_owner_t;

typedef struct {
    dotr_effect_owner_t *owner;
    uint64_t epoch;
    uint64_t image_generation;
} dotr_effect_ticket_t;

/* Reserve the chosen effect slot before acquiring the member. The caller
 * preserves the provider and work until close succeeds. Keep the ticket
 * private while calling the initializer through invoke. */
int dotr_effect_owner_begin(dotr_effect_owner_t *owner, const dotr_effect_provider_t *provider,
                            uint32_t member, void *work, dotr_effect_ticket_t *ticket);

/* Arm completion after successful initialization and before exposing the
 * admitted instance to the game. Preserve context through close. Closing
 * an unpublished instance releases its image without running completion. */
int dotr_effect_owner_publish(dotr_effect_ticket_t ticket, dotr_effect_completion_t complete,
                              void *context);

/* The resident thunk may read a saved module address only inside this call.
 * It returns adapter status separately from the game result. The caller
 * uses game_result only when the invocation succeeds. */
int dotr_effect_owner_invoke(dotr_effect_ticket_t ticket, dotr_effect_call_t call,
                             void *context, int32_t *result);

/* Close admission immediately. A close requested within an active thunk or
 * completion returns -EAGAIN. The scene thread retries after the outer
 * resident caller has finished any post-call work on this instance.
 * Completion includes the wrapper's original-owner cleanup and runs once.
 * Only success allows reuse of the slot and work. A provider release error
 * leaves custody with this owner and a retry resumes at that release. */
int dotr_effect_owner_close(dotr_effect_ticket_t ticket);

#endif
