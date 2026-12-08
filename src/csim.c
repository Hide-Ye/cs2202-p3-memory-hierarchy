#define _POSIX_C_SOURCE 200809L

#include "cache.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    uint64_t hits;
    uint64_t misses;
    uint64_t evictions;
} Stats;

static void usage(FILE *output, const char *program)
{
    fprintf(output, "Usage: %s -s <set bits> -E <ways> -b <block bits> -t <trace>\n", program);
}

static const char *skip_space(const char *text)
{
    while (isspace((unsigned char)*text)) {
        ++text;
    }
    return text;
}

static bool parse_number(const char *text, int base, uint64_t *value, const char **next)
{
    if (!text || !(base == 16 ? isxdigit((unsigned char)*text) : isdigit((unsigned char)*text))) {
        return false;
    }

    char *end;
    errno = 0;
    uintmax_t number = strtoumax(text, &end, base);
    if (errno == ERANGE || number > UINT64_MAX) {
        return false;
    }

    *value = (uint64_t)number;
    *next = end;
    return true;
}

static bool parse_arg(const char *text, uint64_t *value)
{
    const char *end;
    return parse_number(text, 10, value, &end) && *end == '\0';
}

static bool parse_access(const char *line, char *operation, uint64_t *address)
{
    *operation = *line++;
    if (!strchr("ILSM", *operation) || !isspace((unsigned char)*line)) {
        return false;
    }

    const char *next;
    uint64_t size;
    return parse_number(skip_space(line), 16, address, &next) && *next == ',' &&
           parse_number(next + 1, 10, &size, &next) && size > 0 && *skip_space(next) == '\0';
}

static void record_access(Cache *cache, Stats *stats, uint64_t address)
{
    CacheResult result = cache_access(cache, address);
    if (result == CACHE_HIT) {
        ++stats->hits;
    } else {
        ++stats->misses;
        stats->evictions += result == CACHE_MISS_WITH_EVICTION;
    }
}

static bool replay(FILE *input, const char *path, Cache *cache, Stats *stats)
{
    char *line = NULL;
    size_t capacity = 0;
    size_t line_number = 0;
    bool ok = true;

    while (getline(&line, &capacity, input) >= 0) {
        ++line_number;
        const char *record = skip_space(line);
        if (*record == '\0') {
            continue;
        }

        char operation;
        uint64_t address;
        if (!parse_access(record, &operation, &address)) {
            fprintf(stderr, "%s:%zu: invalid trace record\n", path, line_number);
            ok = false;
            break;
        }
        if (operation == 'I') {
            continue;
        }

        // Cache Lab counts the starting block only and treats M as read, then write.
        record_access(cache, stats, address);
        if (operation == 'M') {
            record_access(cache, stats, address);
        }
    }

    if (ok && !feof(input)) {
        perror(path);
        ok = false;
    }
    free(line);
    return ok;
}

int main(int argc, char **argv)
{
    const char *set_arg = NULL;
    const char *ways_arg = NULL;
    const char *block_arg = NULL;
    const char *path = NULL;

    int option;
    while ((option = getopt(argc, argv, "hs:E:b:t:")) != -1) {
        switch (option) {
        case 'h':
            usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        case 's':
            set_arg = optarg;
            break;
        case 'E':
            ways_arg = optarg;
            break;
        case 'b':
            block_arg = optarg;
            break;
        case 't':
            path = optarg;
            break;
        default:
            usage(stderr, argv[0]);
            return EXIT_FAILURE;
        }
    }

    uint64_t set_bits;
    uint64_t ways;
    uint64_t block_bits;
    if (optind != argc || !path || !parse_arg(set_arg, &set_bits) ||
        !parse_arg(ways_arg, &ways) || !parse_arg(block_arg, &block_bits) ||
        set_bits >= 64 || block_bits >= 64 || ways == 0 || ways > SIZE_MAX) {
        usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    FILE *input = fopen(path, "r");
    if (!input) {
        perror(path);
        return EXIT_FAILURE;
    }

    Cache cache;
    if (!cache_init(&cache, (unsigned)set_bits, (size_t)ways, (unsigned)block_bits)) {
        fprintf(stderr, "Invalid cache geometry or allocation failed\n");
        fclose(input);
        return EXIT_FAILURE;
    }

    Stats stats = {0};
    bool ok = replay(input, path, &cache, &stats);
    cache_destroy(&cache);
    fclose(input);
    if (!ok) {
        return EXIT_FAILURE;
    }

    printf("hits:%" PRIu64 " misses:%" PRIu64 " evictions:%" PRIu64 "\n",
           stats.hits, stats.misses, stats.evictions);
    return EXIT_SUCCESS;
}
