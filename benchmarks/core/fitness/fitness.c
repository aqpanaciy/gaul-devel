/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../meter.h"
#include <gaul.h>
#include "../../continuous/tasks.h"
#include "../../multi/zdt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BASE, RESCORE, REJECT, CLIMB, ROSEN, ZDT };
enum { INITIAL, CHILD, PARENT, REJECTED, LOCAL, BINS };
#define OFFSET UINT64_C(14695981039346656037)
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(3); } } while (0)

static int scenario, delay, local, total, calls[BINS], parent_generation = -1;
static double times[BINS];
static volatile double sink;
static real_task task;
static uint64_t evaluations = OFFSET;
#ifdef K4_detail
static FILE *detail;
#endif

static uint64_t mix(uint64_t h, uint64_t v)
{
    return (h ^ v) * UINT64_C(1099511628211);
}

static uint64_t number(uint64_t h, double x)
{
    uint64_t bits;
    memcpy(&bits, &x, sizeof bits);
    return mix(h, bits);
}

static uint64_t fingerprint(uint64_t h, entity *e)
{
    int i;
    if (scenario < ROSEN) {
        uint64_t word;
        memcpy(&word, e->chromosome[0], sizeof word);
        h = mix(h, word);
    } else {
        for (i = 0; i < task.n; ++i)
            h = number(h, ((double *)e->chromosome[0])[i]);
        if (scenario == ZDT) {
            h = number(h, e->fitvector[0]);
            h = number(h, e->fitvector[1]);
        }
    }
    return number(h, e->fitness);
}

static uint64_t population_hash(population *p)
{
    int i;
    uint64_t h = OFFSET;
    for (i = 0; i < p->size; ++i) h = fingerprint(h, p->entity_iarray[i]);
    return h;
}

#ifdef K4_trace
static boolean snapshot(int generation, population *p)
{
    random_state rng = random_get_state();
    uint64_t r = OFFSET;
    int i;
    for (i = 0; i < RANDOM_NUM_STATE_VALS; ++i) r = mix(r, rng.v[i]);
    r = mix(mix(mix(r, rng.j), rng.k), rng.x);
    printf("trace,%d,%d,%d,%016llx,%016llx,%016llx\n", generation, p->size, total,
           (unsigned long long)population_hash(p), (unsigned long long)evaluations,
           (unsigned long long)r);
    return TRUE;
}
#else
#define snapshot NULL
#endif

static boolean evaluate(population *p, entity *e)
{
    int i, reject = scenario == REJECT && p->generation > 0 && (total+1)%10 == 0;
#if !defined(K4_clean)
    int bin;
    /* Sequential Darwin evaluates the appended children first, then parents
       starting at rank zero. No rank or ID scans are needed here. */
    if (scenario == RESCORE && e == p->entity_iarray[0]) parent_generation = p->generation;
    bin = local ? LOCAL : !p->generation ? INITIAL : reject ? REJECTED :
          parent_generation == p->generation ? PARENT : CHILD;
    calls[bin]++;
#endif
    total++;
#ifdef K4_phases
    double start = k1_ms();
#endif
    if (scenario < ROSEN) {
        int ones = 0;
        for (i = 0; i < 64; ++i) ones += ga_bit_get(e->chromosome[0], i) ? 1 : 0;
        e->fitness = ones;
    } else {
        double *x = e->chromosome[0];
        CHECK(real_clip(&task, x) >= 0);
        if (scenario == ROSEN) e->fitness = -real_value(&task, x, task.n);
        else {
            e->fitvector[0] = -x[0];
            e->fitvector[1] = -zdt_second(3, x);
            e->fitness = e->fitvector[0] + e->fitvector[1];
        }
        CHECK(isfinite(e->fitness));
    }
    if (delay) {
        double work = e->fitness;
        for (i = 0; i < delay; ++i) work = sin(work + 0.25);
        sink = work;
    }
#ifdef K4_phases
    times[bin] += k1_ms() - start;
#endif
#ifdef K4_trace
    evaluations = fingerprint(mix(evaluations, bin), e);
#endif
#ifdef K4_detail
    CHECK(fwrite(e->chromosome[0], sizeof(double), task.n, detail) == (size_t)task.n);
    CHECK(fwrite(&e->fitness, sizeof(double), 1, detail) == 1);
    if (scenario == ZDT) CHECK(fwrite(e->fitvector, sizeof(double), 2, detail) == 2);
#endif
    return reject ? FALSE : TRUE;
}

static boolean flip(population *p, entity *parent, entity *child, int c, int i)
{
    /* Next ascent reuses its candidate. Only the bit genome is scored. */
    memcpy(child->chromosome[c], parent->chromosome[c], p->len_chromosomes / 8);
    ga_bit_invert(child->chromosome[c], i);
    return TRUE;
}

static population *setup(int n)
{
    population *p;
    if (scenario < ROSEN) {
        p = ga_genesis_bitstring(n, 1, 64, snapshot, NULL, NULL, NULL, evaluate,
            ga_seed_bitstring_random, NULL, ga_select_one_bestof2, ga_select_two_bestof2,
            ga_mutate_bitstring_singlepoint, ga_crossover_bitstring_doublepoints, NULL, NULL);
    } else {
        if (scenario == ROSEN) CHECK(real_init(&task, "rosenbrock", 20));
        else { task.n = ZDT_DIM; task.lo = 0; task.hi = 1; }
        p = ga_genesis_double(n, 1, task.n, snapshot, NULL, NULL, NULL, evaluate,
            ga_seed_double_random, NULL, ga_select_one_bestof2, ga_select_two_bestof2,
            ga_mutate_double_singlepoint_randomize, ga_crossover_double_doublepoints, NULL, NULL);
        CHECK(p);
        ga_population_set_allele_min_double(p, task.lo);
        ga_population_set_allele_max_double(p, task.hi);
        if (scenario == ZDT) CHECK(ga_population_set_fitness_dimensions(p, 2));
    }
    CHECK(p);
    ga_population_set_parameters(p, GA_SCHEME_DARWIN,
        scenario == ZDT ? GA_ELITISM_PARETO_SET_SURVIVE :
        scenario == RESCORE ? GA_ELITISM_RESCORE_PARENTS : GA_ELITISM_PARENTS_DIE,
        0.9, 0.1, 0);
    if (scenario == CLIMB) ga_population_set_hillclimbing_parameters(p, flip);
    return p;
}

int main(int argc, char **argv)
{
    int i, n, done;
    population *p;
    double start, elapsed, floor_ms = 0;
#ifdef K4_detail
    if (argc != 6) return 2;
#else
    if (argc != 5) return 2;
#endif
    n = atoi(argv[1]);
    scenario = atoi(argv[3]);
    delay = atoi(argv[4]);
    if (n < 100 || n > 10000 || n%100 || scenario < BASE || scenario > ZDT ||
        (delay != 0 && delay != 256)) return 2;
#ifdef K4_detail
    CHECK(scenario >= ROSEN);
    detail = fopen(argv[5], "wbx");
    CHECK(detail);
#endif
    random_seed((unsigned)strtoul(argv[2], NULL, 10));
    p = setup(n);
    CHECK(!total);
#ifdef K4_phases
    for (i = 0; i < 100000; ++i) {
        double a = k1_ms();
        floor_ms += k1_ms() - a;
    }
    floor_ms /= 100000;
#endif
    start = k1_ms();
    done = ga_evolution(p, 3);
    if (scenario == CLIMB) {
        entity *best = ga_entity_clone(p, p->entity_iarray[0]);
        local = 1;
        CHECK(ga_next_ascent_hillclimbing(p, best, n) == n);
    }
    elapsed = k1_ms() - start;
    CHECK(done == 3 && p->size > 0);
#ifdef K4_trace
    if (local) snapshot(4, p);
#endif
    printf("run,%d,%d,%016llx,%.9f,%.12f", p->size, total,
           (unsigned long long)population_hash(p), elapsed, floor_ms);
    for (i = 0; i < BINS; ++i) printf(",%d,%.9f", calls[i], times[i]);
    puts("");
    CHECK(ga_extinction(p));
#ifdef K4_detail
    CHECK(fclose(detail) == 0);
#endif
    return 0;
}
