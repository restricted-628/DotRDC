#ifndef DOTR_FIELD_PACKETS_H
#define DOTR_FIELD_PACKETS_H

#include <stddef.h>

typedef struct {
    void *packets;
    size_t capacity, bytes;
} dotr_field_packet_buffer_t;

#endif
