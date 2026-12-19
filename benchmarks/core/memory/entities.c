/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../meter.h"
#include <gaul.h>
#include <gaul/log_util.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef COUNTS
#include "probe.h"
GAULFUNC stats *study_meter(void);
static stats *m;
#endif

double peak_bytes(void);
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(3); } } while (0)
#define TAG(e) (((int *)(e)->chromosome[0])[0])
#define MAX_N 10000
static int ids[MAX_N], alive[MAX_N], deaths, messages, evaluations;
static double start;
static uint64_t mix(uint64_t h, uint64_t v)
{
    return (h ^ v) * UINT64_C(1099511628211);
}

static void begin(void)
{
#ifdef COUNTS
    uint64_t live = m->live;
    memset(m, 0, sizeof *m);
    m->live = m->peak = live;
#endif
    messages = deaths = evaluations = 0;
    start = k1_ms();
}

static void finish(const char *phase, population *p, int bits)
{
    double elapsed = k1_ms() - start;
    uint64_t h = UINT64_C(14695981039346656037);
    int i, count = 0;
    if (p) {
        for (i = 0; i < p->max_size; ++i) count += p->entity_array[i] != NULL;
        CHECK(count == p->size && !p->entity_iarray[count]);
        for (i = 0; i < count; ++i) {
            entity *e = p->entity_iarray[i];
            uint64_t word;
            CHECK(e);
            if (bits) {
                memcpy(&word, e->chromosome[0], sizeof word);
                h = mix(h, (uint64_t)e->fitness);
            } else {
                int tag = TAG(e);
                CHECK(tag >= 0 && tag < MAX_N && alive[tag] && p->entity_array[ids[tag]] == e);
                word = tag;
                h = mix(h, ids[tag]);
            }
            h = mix(h, word);
        }
    }
    fprintf(stderr, "%s,%d,%d,%d,%d,%d,%016llx,%.9f", phase, count, p ? p->max_size : 0,
            deaths, messages, evaluations, (unsigned long long)h, elapsed);
#ifdef COUNTS
#define FIELD(x) fprintf(stderr, ",%llu", (unsigned long long)(x))
    FIELD(m->id_calls); FIELD(m->id_slots); FIELD(m->rank_calls); FIELD(m->rank_slots);
    FIELD(m->free_calls); FIELD(m->free_slots); FIELD(m->copies - m->sentinels);
    FIELD(m->sentinels); FIELD(m->copies * sizeof(entity *)); FIELD(m->growths);
    FIELD(m->allocs); FIELD(m->reallocs); FIELD(m->frees); FIELD(m->requested);
    FIELD(m->peak); FIELD(m->live);
#else
    fprintf(stderr, ",%.0f", peak_bytes());
#endif
    fputc('\n', stderr);
}

static void destroy(population *p, entity *e)
{
    int tag = TAG(e);
    CHECK(tag >= 0 && tag < MAX_N && alive[tag]);
    alive[tag] = 0;
    deaths++;
    ga_chromosome_integer_deallocate(p, e);
}

static population *create(int stable)
{
    population *p = ga_population_new(stable, 1, 1);
    CHECK(p);
    p->chromosome_constructor = ga_chromosome_integer_allocate;
    p->chromosome_destructor = destroy;
    return p;
}

static void fill(population *p, int n)
{
    while (p->size < n) {
        int tag = p->size;
        entity *e = ga_get_free_entity(p);
        CHECK(e && !alive[tag]);
        alive[tag] = 1;
        TAG(e) = tag;
        ids[tag] = p->free_index;
        e->fitness = tag;
    }
}

static void cycle(int n, int mode)
{
    static const char *names[] = {"rank", "address", "id", "batch"};
    int i, cap, target = n / 2, pos = n / 4;
    population *p;
    begin();
    p = create(n / 8);
    if (!mode) finish("create", p, 0);
    begin();
    fill(p, n);
    if (!mode) finish("grow", p, 0);
    cap = p->max_size;
    begin();
    if (mode == 3) CHECK(ga_genocide(p, target));
    else for (i = 0; i < n - target; ++i) {
        if (!mode) CHECK(ga_entity_dereference_by_rank(p, pos));
        else if (mode == 1) CHECK(ga_entity_dereference(p, p->entity_iarray[pos]));
        else CHECK(ga_entity_dereference_by_id(p, ids[pos+i]));
    }
    finish(names[mode], p, 0);
    CHECK(deaths == n-target && p->size == target && p->max_size == cap);
    for (i = 0; i < target; ++i)
        CHECK(TAG(p->entity_iarray[i]) == (mode == 3 || i < pos ? i : i+n-target));
    if (mode == 3) {
        begin();
        CHECK(ga_genocide(p, 0));
        finish("empty", p, 0);
        CHECK(deaths == target && p->max_size == cap);
        begin();
        fill(p, n);
        finish("refill", p, 0);
        CHECK(p->max_size == cap);
        begin();
        for (i = 0; i < target; ++i) {
            int id = ids[n-1];
            CHECK(ga_entity_dereference_by_rank(p, n-1));
            fill(p, n);
            CHECK(ids[n-1] == id);
        }
        finish("reuse", p, 0);
        CHECK(deaths == target);
    }
    i = p->size;
    begin();
    CHECK(ga_extinction(p));
    if (mode == 3) finish("destroy", NULL, 0);
    CHECK(deaths == i);
#ifdef COUNTS
    CHECK(m->live == 0);
#endif
}

static void sink(enum log_level_type level, const char *fn, const char *file,
                 int line, const char *message)
{
    (void)level; (void)fn; (void)file; (void)line; (void)message;
    messages++;
}

static boolean score(population *p, entity *e)
{
    int i, total = 0;
    (void)p;
    evaluations++;
    for (i = 0; i < 64; ++i) total += ga_bit_get(e->chromosome[0], i) ? 1 : 0;
    e->fitness = total;
    return TRUE;
}

static void evolution(int n, unsigned seed, int verbose)
{
    population *p;
    log_init(verbose ? LOG_VERBOSE : LOG_NONE, NULL, sink, FALSE);
    random_seed(seed);
    p = ga_genesis_bitstring(n, 1, 64, NULL, NULL, NULL, NULL, score,
        ga_seed_bitstring_random, NULL, ga_select_one_bestof2, ga_select_two_bestof2,
        ga_mutate_bitstring_singlepoint, ga_crossover_bitstring_doublepoints, NULL, NULL);
    CHECK(p);
    ga_population_set_parameters(p, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_DIE, 0.9, 0.1, 0);
    begin();
    CHECK(ga_evolution(p, 3) == 3);
    finish(verbose ? "verbose" : "silent", p, 1);
    CHECK(ga_extinction(p));
    log_set_level(LOG_NONE);
}

#ifdef COUNTS
static int fault(int which)
{
    int i;
    population *p;
    if (!which) m->fail = 1;
    p = create(16);
    if (which == 3) {
        fill(p, 32);
        m->fail = 1;
        CHECK(ga_population_sort(p) && !m->fail);
        for (i = 0; i < 32; ++i) CHECK(TAG(p->entity_iarray[i]) == 31-i);
        CHECK(ga_extinction(p) && deaths == 32);
        return 0;
    }
    fill(p, p->max_size-1);
    m->fail = which;
    ga_get_free_entity(p);
    return 4;
}
#endif

int main(int argc, char **argv)
{
    int n, i;
    unsigned seed;
#ifdef COUNTS
    m = study_meter();
    if (argc == 2) return fault(atoi(argv[1]));
#endif
    if (argc != 3) return 2;
    n = atoi(argv[1]);
    seed = (unsigned)strtoul(argv[2], NULL, 10);
    if (n < 100 || n > MAX_N || n % 4) return 2;
    for (i = 0; i < 4; ++i) cycle(n, i);
    begin();
    {
        population *p = create(n / 8);
        fill(p, n);
        finish("restart", p, 0);
        CHECK(ga_extinction(p) && deaths == n);
    }
    evolution(n, seed, seed % 2);
    evolution(n, seed, 1 - seed % 2);
    begin();
    finish("end", NULL, 0);
    return 0;
}
