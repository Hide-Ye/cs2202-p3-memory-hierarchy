#define _POSIX_C_SOURCE 200809L

#include "cache.h"
#include "threec.h"

#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint64_t set_bits;
    uint64_t ways;
    uint64_t block_bits;
} Geometry;

typedef struct {
    Cache cache;
    ThreeC *classifier;
    uint64_t hits;
    uint64_t misses;
    uint64_t evictions;
    uint64_t miss_types[THREEC_ERROR];
} Level;

typedef struct {
    // Valid victim blocks, newest first.
    uint64_t *blocks;
    size_t count;
    size_t capacity;
    uint64_t hits_by_kind[THREEC_ERROR];
} Victim;

typedef struct {
    CacheResult result;
    MissKind kind;
    uint64_t evicted;
} Access;

typedef struct {
    Victim victim;
    Level l1;
    Level l2;
    bool two_levels;
    uint64_t demand_accesses;
} Simulation;

static void usage(FILE *output, const char *program)
{
    fprintf(output, "Usage: %s -s <set bits> -E <ways> -b <block bits> -t <trace>\n"
                    "       [--l2 <set bits>,<ways>,<block bits> [--victim <entries>]]\n", program);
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

static bool parse_geometry(const char *text, Geometry *geometry)
{
    const char *end;
    return parse_number(text, 10, &geometry->set_bits, &end) && *end == ',' &&
           parse_number(end + 1, 10, &geometry->ways, &end) && *end == ',' &&
           parse_arg(end + 1, &geometry->block_bits);
}

static bool parse_access(const char *line, char *operation, uint64_t *address, uint64_t *size)
{
    *operation = *line++;
    if (!strchr("ILSM", *operation) || !isspace((unsigned char)*line)) {
        return false;
    }

    const char *next;
    return parse_number(skip_space(line), 16, address, &next) && *next == ',' &&
           parse_number(next + 1, 10, size, &next) && *size > 0 && *skip_space(next) == '\0';
}

static bool init_level(Level *level, Geometry geometry, bool classify)
{
    if (geometry.set_bits >= 64 || geometry.block_bits >= 64 ||
        geometry.ways == 0 || geometry.ways > SIZE_MAX ||
        !cache_init(&level->cache, (unsigned)geometry.set_bits,
                    (size_t)geometry.ways, (unsigned)geometry.block_bits)) {
        return false;
    }

    if (classify) {
        level->classifier = threec_create(level->cache.set_count * level->cache.ways);
        return level->classifier != NULL;
    }
    return true;
}

static void destroy_level(Level *level)
{
    threec_destroy(level->classifier);
    cache_destroy(&level->cache);
}

static bool access_level(Level *level, uint64_t address, Access *access)
{
    MissKind kind = THREEC_ERROR;
    if (level->classifier) {
        kind = threec_access(level->classifier, address >> level->cache.block_bits);
        if (kind == THREEC_ERROR) {
            return false;
        }
    }

    CacheResult result = cache_access(&level->cache, address, &access->evicted);
    access->result = result;
    access->kind = kind;
    if (result != CACHE_HIT) {
        ++level->misses;
        level->evictions += result == CACHE_MISS_WITH_EVICTION;
        if (level->classifier) {
            ++level->miss_types[kind];
        }
    } else {
        ++level->hits;
    }
    return true;
}

static bool victim_lookup(Victim *victim, uint64_t block, const Access *l1)
{
    size_t position = 0;
    while (position < victim->count && victim->blocks[position] != block) {
        ++position;
    }
    bool hit = position < victim->count;
    if (hit) {
        ++victim->hits_by_kind[l1->kind];
        --victim->count;
        memmove(victim->blocks + position, victim->blocks + position + 1,
                (victim->count - position) * sizeof(*victim->blocks));
    }
    if (l1->result == CACHE_MISS_WITH_EVICTION) {
        if (victim->count < victim->capacity) {
            ++victim->count;
        }
        memmove(victim->blocks + 1, victim->blocks,
                (victim->count - 1) * sizeof(*victim->blocks));
        victim->blocks[0] = l1->evicted;
    }
    return hit;
}

static bool access_operation(Simulation *sim, uint64_t address, uint64_t last_address)
{
    unsigned bits = sim->l1.cache.block_bits;
    uint64_t last_block = last_address >> bits;

    ++sim->demand_accesses;
    for (uint64_t block = address >> bits;; ++block) {
        Access l1 = {0};
        if (!access_level(&sim->l1, block << bits, &l1)) {
            return false;
        }
        if (sim->two_levels && l1.result != CACHE_HIT) {
            bool rescued = sim->victim.capacity && victim_lookup(&sim->victim, block, &l1);
            Access l2;
            if (!rescued && !access_level(&sim->l2, block << bits, &l2)) {
                return false;
            }
        }
        if (block == last_block) {
            return true;
        }
    }
}

static bool replay(FILE *input, const char *path, Simulation *sim)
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
        uint64_t size;
        if (!parse_access(record, &operation, &address, &size)) {
            fprintf(stderr, "%s:%zu: invalid trace record\n", path, line_number);
            ok = false;
            break;
        }
        if (operation == 'I') {
            continue;
        }

        // The legacy Cache Lab mode queries only the first block of a reference.
        uint64_t last_address = address;
        if (sim->two_levels) {
            if (size - 1 > UINT64_MAX - address) {
                fprintf(stderr, "%s:%zu: access exceeds the address space\n", path, line_number);
                ok = false;
                break;
            }
            last_address += size - 1;
        }

        // For M, complete the read across all covered blocks before starting the write.
        if (!access_operation(sim, address, last_address) ||
            (operation == 'M' && !access_operation(sim, address, last_address))) {
            fprintf(stderr, "%s:%zu: failed to allocate 3C history\n", path, line_number);
            ok = false;
            break;
        }
    }

    if (ok && !feof(input)) {
        perror(path);
        ok = false;
    }
    free(line);
    return ok;
}

static void print_level(const char *name, const Level *level)
{
    printf("%s accesses:%" PRIu64 " hits:%" PRIu64 " misses:%" PRIu64
           " evictions:%" PRIu64 " compulsory:%" PRIu64 " capacity:%" PRIu64
           " conflict:%" PRIu64 "\n", name, level->hits + level->misses,
           level->hits, level->misses, level->evictions, level->miss_types[MISS_COMPULSORY],
           level->miss_types[MISS_CAPACITY], level->miss_types[MISS_CONFLICT]);
}

int main(int argc, char **argv)
{
    const struct option options[] = {
        {"l2", required_argument, NULL, 'l'},
        {"victim", required_argument, NULL, 'v'},
        {0},
    };
    const char *set_arg = NULL;
    const char *ways_arg = NULL;
    const char *block_arg = NULL;
    const char *path = NULL;
    const char *l2_arg = NULL;
    uint64_t victim_entries = 0;

    int option;
    while ((option = getopt_long(argc, argv, "hs:E:b:t:", options, NULL)) != -1) {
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
        case 'v':
            if (!parse_arg(optarg, &victim_entries) || victim_entries > SIZE_MAX / sizeof(uint64_t)) {
                usage(stderr, argv[0]);
                return EXIT_FAILURE;
            }
            break;
        case 'l':
            l2_arg = optarg;
            break;
        default:
            usage(stderr, argv[0]);
            return EXIT_FAILURE;
        }
    }

    Geometry l1;
    Geometry l2;
    if (optind != argc || !path || !parse_arg(set_arg, &l1.set_bits) ||
        !parse_arg(ways_arg, &l1.ways) || !parse_arg(block_arg, &l1.block_bits) ||
        (l2_arg && !parse_geometry(l2_arg, &l2))) {
        usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }
    if (victim_entries && !l2_arg) {
        fprintf(stderr, "Victim cache requires --l2\n");
        return EXIT_FAILURE;
    }
    if (l2_arg && l1.block_bits != l2.block_bits) {
        fprintf(stderr, "L1 and L2 must have the same block size\n");
        return EXIT_FAILURE;
    }

    FILE *input = fopen(path, "r");
    if (!input) {
        perror(path);
        return EXIT_FAILURE;
    }

    Simulation sim = {.two_levels = l2_arg != NULL};
    bool ok = init_level(&sim.l1, l1, sim.two_levels) &&
              (!sim.two_levels || init_level(&sim.l2, l2, true));
    if (ok && victim_entries) {
        sim.victim.capacity = (size_t)victim_entries;
        sim.victim.blocks = calloc(sim.victim.capacity, sizeof(*sim.victim.blocks));
        ok = sim.victim.blocks != NULL;
    }
    if (ok) {
        ok = replay(input, path, &sim);
    } else {
        fprintf(stderr, "Invalid cache geometry or allocation failed\n");
    }
    fclose(input);

    if (ok && sim.two_levels) {
        printf("demand_accesses:%" PRIu64 "\n", sim.demand_accesses);
        print_level("L1", &sim.l1);
        print_level("L2", &sim.l2);
        if (sim.victim.capacity) {
            const uint64_t *h = sim.victim.hits_by_kind;
            printf("VC queries:%" PRIu64 " hits:%" PRIu64 " compulsory:%" PRIu64
                   " capacity:%" PRIu64 " conflict:%" PRIu64 "\n", sim.l1.misses,
                   h[MISS_COMPULSORY] + h[MISS_CAPACITY] + h[MISS_CONFLICT],
                   h[MISS_COMPULSORY], h[MISS_CAPACITY], h[MISS_CONFLICT]);
        }
    } else if (ok) {
        printf("hits:%" PRIu64 " misses:%" PRIu64 " evictions:%" PRIu64 "\n",
               sim.l1.hits, sim.l1.misses, sim.l1.evictions);
    }

    free(sim.victim.blocks);
    destroy_level(&sim.l2);
    destroy_level(&sim.l1);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
