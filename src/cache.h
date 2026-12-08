#ifndef CS2202_CACHE_H
#define CS2202_CACHE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct CacheLine CacheLine;

typedef struct {
    size_t set_count;
    size_t ways;
    unsigned block_bits;
    uint64_t clock;
    CacheLine *lines;
} Cache;

typedef enum {
    CACHE_HIT,
    CACHE_MISS,
    CACHE_MISS_WITH_EVICTION
} CacheResult;

bool cache_init(Cache *cache, unsigned set_bits, size_t ways, unsigned block_bits);
CacheResult cache_access(Cache *cache, uint64_t address, uint64_t *evicted_block);
void cache_destroy(Cache *cache);

#endif
