/* Copyright (C) 2026 Joseph Black */
#ifndef DOTR_MEDIA_EXECUTOR_H
#define DOTR_MEDIA_EXECUTOR_H

#include <stddef.h>
#include <stdint.h>

typedef struct fiber_service fiber_service_t;
enum dotr_media_service { DOTR_MEDIA_SFD, DOTR_MEDIA_ADX, DOTR_MEDIA_SERVICES };
struct dotr_media_executor;
struct dotr_media_stack { void *memory; size_t bytes; };

/* A bounded slice over buffered input. It may write only unpublished output.
 * The game may use that output after collecting this slice's scalar result. */
typedef int (*dotr_media_slice_t)(fiber_service_t *self, void *context);

/* The creating game thread serializes every API call. Stacks are borrowed
 * until successful destroy, independent of the lifetime of any binding. */
struct dotr_media_executor *dotr_media_executor_create(
    const struct dotr_media_stack stacks[DOTR_MEDIA_SERVICES]);
int dotr_media_executor_destroy(struct dotr_media_executor *);

/* Bind a source to an idle slot and issue a new nonzero generation.
 * Retire the binding and any separate I/O or output leases before freeing it. */
int dotr_media_bind(struct dotr_media_executor *, enum dotr_media_service,
                   dotr_media_slice_t slice, void *context, uint32_t *generation);
int dotr_media_request(struct dotr_media_executor *, enum dotr_media_service, uint32_t generation);
/* EAGAIN means no result to collect yet. An old generation gives ESTALE. */
int dotr_media_take(struct dotr_media_executor *, enum dotr_media_service,
                    uint32_t generation, int *result);
/* Close admission, discard an uncollected result and request worker release.
 * Repeating cancel for the current generation is safe. */
int dotr_media_cancel(struct dotr_media_executor *, enum dotr_media_service, uint32_t generation);
/* 1 confirms worker release for this generation, 0 means pending, -1 errors.
 * After the caller takes a natural-end result it still retires the binding. */
int dotr_media_idle(struct dotr_media_executor *, enum dotr_media_service, uint32_t generation);

/* Run the native retryable shutdown on its game owner after main returns
 * from the scene loop, or after a failed media bootstrap. */
int dotr_media_finish_game(int startup_error, int (*shutdown_step)(void));

#endif
