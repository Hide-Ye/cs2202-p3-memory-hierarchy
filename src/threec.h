#ifndef CS2202_THREEC_H
#define CS2202_THREEC_H

#include <stddef.h>
#include <stdint.h>

typedef struct ThreeC ThreeC;

typedef enum {
    MISS_COMPULSORY,
    MISS_CAPACITY,
    MISS_CONFLICT,
    THREEC_ERROR
} MissKind;

ThreeC *threec_create(size_t line_count);
// Advance the shadow LRU on every access; count the returned kind only on a real miss.
MissKind threec_access(ThreeC *model, uint64_t block);
void threec_destroy(ThreeC *model);

#endif
