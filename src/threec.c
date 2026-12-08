#include "threec.h"

#include <stdlib.h>

typedef struct Block {
    uint64_t number;
    struct Block *next_in_bucket;
    struct Block *older;
    struct Block *newer;
} Block;

struct ThreeC {
    Block **buckets;
    size_t bucket_count;
    size_t seen_count;
    size_t max_resident;
    size_t resident;
    Block lru;
};

static size_t bucket_for(uint64_t block, size_t count)
{
    block ^= block >> 33;
    block *= UINT64_C(0xff51afd7ed558ccd);
    block ^= block >> 33;
    return (size_t)(block & (count - 1));
}

ThreeC *threec_create(size_t line_count)
{
    ThreeC *model = calloc(1, sizeof(*model));
    if (!model) {
        return NULL;
    }

    model->bucket_count = 64;
    model->buckets = calloc(model->bucket_count, sizeof(*model->buckets));
    if (!model->buckets) {
        free(model);
        return NULL;
    }

    model->max_resident = line_count;
    model->lru.older = &model->lru;
    model->lru.newer = &model->lru;
    return model;
}

static int grow_history(ThreeC *model)
{
    if (model->bucket_count > SIZE_MAX / sizeof(*model->buckets) / 2) {
        return 0;
    }

    size_t count = model->bucket_count * 2;
    Block **buckets = calloc(count, sizeof(*buckets));
    if (!buckets) {
        return 0;
    }

    for (size_t i = 0; i < model->bucket_count; ++i) {
        Block *entry = model->buckets[i];
        while (entry) {
            Block *next = entry->next_in_bucket;
            size_t slot = bucket_for(entry->number, count);
            entry->next_in_bucket = buckets[slot];
            buckets[slot] = entry;
            entry = next;
        }
    }

    free(model->buckets);
    model->buckets = buckets;
    model->bucket_count = count;
    return 1;
}

static void unlink_resident(Block *entry)
{
    entry->older->newer = entry->newer;
    entry->newer->older = entry->older;
    entry->newer = NULL;
    entry->older = NULL;
}

MissKind threec_access(ThreeC *model, uint64_t block)
{
    size_t slot = bucket_for(block, model->bucket_count);
    Block *entry = model->buckets[slot];
    while (entry && entry->number != block) {
        entry = entry->next_in_bucket;
    }

    MissKind kind;
    if (!entry) {
        if (model->seen_count == model->bucket_count && !grow_history(model)) {
            return THREEC_ERROR;
        }

        slot = bucket_for(block, model->bucket_count);
        entry = malloc(sizeof(*entry));
        if (!entry) {
            return THREEC_ERROR;
        }
        *entry = (Block){.number = block, .next_in_bucket = model->buckets[slot]};
        model->buckets[slot] = entry;
        ++model->seen_count;
        kind = MISS_COMPULSORY;
    } else {
        kind = entry->newer ? MISS_CONFLICT : MISS_CAPACITY;
    }

    // The index retains history after a block leaves the fully associative cache.
    if (entry->newer) {
        unlink_resident(entry);
    } else if (model->resident == model->max_resident) {
        unlink_resident(model->lru.newer);
    } else {
        ++model->resident;
    }

    entry->older = model->lru.older;
    entry->newer = &model->lru;
    model->lru.older->newer = entry;
    model->lru.older = entry;
    return kind;
}

void threec_destroy(ThreeC *model)
{
    if (!model) {
        return;
    }
    for (size_t i = 0; i < model->bucket_count; ++i) {
        Block *entry = model->buckets[i];
        while (entry) {
            Block *next = entry->next_in_bucket;
            free(entry);
            entry = next;
        }
    }
    free(model->buckets);
    free(model);
}
