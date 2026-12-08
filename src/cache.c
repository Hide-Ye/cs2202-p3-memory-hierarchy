#include "cache.h"

#include <limits.h>
#include <stdlib.h>

struct CacheLine {
    uint64_t block;
    uint64_t last_used;
};

bool cache_init(Cache *cache, unsigned set_bits, size_t ways, unsigned block_bits)
{
    if (set_bits >= sizeof(size_t) * CHAR_BIT || block_bits >= 64 ||
        set_bits > 64 - block_bits || ways == 0) {
        return false;
    }

    size_t set_count = (size_t)1 << set_bits;
    if (ways > SIZE_MAX / sizeof(CacheLine) / set_count) {
        return false;
    }

    CacheLine *lines = calloc(set_count * ways, sizeof(*lines));
    if (!lines) {
        return false;
    }

    *cache = (Cache){
        .set_count = set_count,
        .ways = ways,
        .block_bits = block_bits,
        .lines = lines,
    };
    return true;
}

CacheResult cache_access(Cache *cache, uint64_t address, uint64_t *evicted_block)
{
    uint64_t block = address >> cache->block_bits;
    size_t set_index = (size_t)(block & (cache->set_count - 1));
    CacheLine *set = cache->lines + set_index * cache->ways;
    CacheLine *replacement = &set[0];

    ++cache->clock;
    for (size_t way = 0; way < cache->ways; ++way) {
        CacheLine *line = &set[way];
        if (line->last_used != 0 && line->block == block) {
            line->last_used = cache->clock;
            return CACHE_HIT;
        }
        if (line->last_used < replacement->last_used) {
            replacement = line;
        }
    }

    // Unused lines have timestamp zero and take priority over LRU eviction.
    CacheResult result = replacement->last_used == 0 ? CACHE_MISS : CACHE_MISS_WITH_EVICTION;
    if (result == CACHE_MISS_WITH_EVICTION) {
        *evicted_block = replacement->block;
    }
    *replacement = (CacheLine){.block = block, .last_used = cache->clock};
    return result;
}

void cache_destroy(Cache *cache)
{
    free(cache->lines);
}
