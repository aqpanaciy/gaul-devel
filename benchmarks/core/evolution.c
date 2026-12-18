/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "meter.h"
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/resource.h>
#endif

double peak_bytes(void);

/* Bound committed process memory on Windows and address space on Linux. */
static int limit_memory(void)
{
#ifdef _WIN32
    HANDLE job = CreateJobObject(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {0};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    limits.ProcessMemoryLimit = 1024u * 1024 * 1024;
    return job && SetInformationJobObject(job, JobObjectExtendedLimitInformation,
                                          &limits, sizeof limits) &&
           AssignProcessToJobObject(job, GetCurrentProcess());
#else
    struct rlimit limits = {1073741824, 1073741824};
    return setrlimit(RLIMIT_AS, &limits) == 0;
#endif
}

static boolean score(population *pop, entity *item)
{
    int i, total = 0;
    for (i = 0; i < 64; ++i)
        total += ga_bit_get(item->chromosome[0], i) ? 1 : 0;
    item->fitness = total;
    ((k1_meter *)pop->data)->calls++;
    return TRUE;
}

static uint64_t bits(entity *item)
{
    uint64_t word;
    memcpy(&word, item->chromosome[0], sizeof word);
    return word;
}

#ifdef K1_TRACE
static uint64_t mix(uint64_t hash, uint64_t value)
{
    return (hash ^ value) * UINT64_C(1099511628211);
}

static boolean snapshot(int g, population *pop)
{
    int i;
    random_state rng = random_get_state();
    uint64_t h = UINT64_C(14695981039346656037), r = h;
    for (i = 0; i < pop->size; ++i) {
        entity *e = pop->entity_iarray[i];
        h = mix(mix(h, bits(e)), (uint64_t)e->fitness);
    }
    for (i = 0; i < RANDOM_NUM_STATE_VALS; ++i) r = mix(r, rng.v[i]);
    r = mix(mix(mix(r, rng.j), rng.k), rng.x);
    printf("trace,%d,%d,%llu,%016llx,%016llx\n", g, pop->size,
           (unsigned long long)((k1_meter *)pop->data)->calls,
           (unsigned long long)h, (unsigned long long)r);
    return TRUE;
}
#else
#define snapshot NULL
#endif

int main(int argc, char **argv)
{
    k1_meter m = {0};
    population *pop;
    int n, g, i, done, size, best;
    uint64_t word;
    double start, created, end, stop;
    if (argc != 4) return 2;
    n = atoi(argv[1]);
    g = atoi(argv[2]);
    if (n < 100 || n > 100000 || g < 1 || g > 30) return 2;
    if (n >= 50000 && !limit_memory()) return 3;
    start = k1_ms();
    random_seed((unsigned)strtoul(argv[3], NULL, 10));
    pop = ga_genesis_bitstring(n, 1, 64, snapshot, NULL, NULL, NULL, score,
        ga_seed_bitstring_random, NULL, ga_select_one_bestof2, ga_select_two_bestof2,
        ga_mutate_bitstring_singlepoint, ga_crossover_bitstring_doublepoints, NULL, &m);
    if (!pop) return 4;
    ga_population_set_parameters(pop, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_DIE, 0.9, 0.1, 0);
    created = k1_ms();
    done = ga_evolution(pop, g);
    size = pop->size;
    best = size ? (int)pop->entity_iarray[0]->fitness : -1;
    word = size ? bits(pop->entity_iarray[0]) : 0;
    end = k1_ms();
    if (!ga_extinction(pop)) return 5;
    stop = k1_ms();
    printf("run,%d,%d,%d,%016llx,%llu,%.0f,%.9f,%.9f,%.9f", done, size, best,
           (unsigned long long)word, (unsigned long long)m.calls, peak_bytes(),
           stop-start, created-start, stop-end);
    for (i = 0; i < 7; ++i) printf(",%.9f", m.phase[i]);
    printf(",%llu,%llu,%llu,%llu\n", (unsigned long long)m.lookups,
           (unsigned long long)m.slots, (unsigned long long)m.shifts,
           (unsigned long long)m.removed);
    return 0;
}
