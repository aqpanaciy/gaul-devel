/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GAUL generational evolution with order crossover and inversion. */
#include "tsp.h"
#include <string.h>

typedef struct {
    ga_mt19937 *rng;
    int (*g)[LIMIT];
    int n, greedy;
    result *out;
} context;

static context *run(population *p)
{
    return ga_population_get_data(p);
}

static int *genes(entity *e)
{
    return e->chromosome[0];
}

static boolean seed_route(population *p, entity *e)
{
    context *c = run(p);
    int *a = genes(e), i;
    if (c->greedy) {
        int seen[LIMIT] = {0};
        a[0] = draw(c->rng, c->n);
        for (i = 1; i < c->n; ++i) {
            seen[a[i-1]] = 1;
            a[i] = nearest(c->g, c->n, c->rng, a[i-1], seen);
            /* Finish the permutation even at a dead end. */
            if (a[i] < 0) {
                int v = 0;
                while (seen[v]) ++v;
                a[i] = v;
            }
        }
    } else {
        for (i = 0; i < c->n; ++i) a[i] = i;
        for (i = c->n - 1; i > 0; --i) {
            int j = draw(c->rng, i + 1), tmp = a[i];
            a[i] = a[j];
            a[j] = tmp;
        }
    }
    return TRUE;
}

static boolean score_route(population *p, entity *e)
{
    context *c = run(p);
    e->fitness = -assess(c->g, c->n, genes(e), c->out);
    return TRUE;
}

static entity *tournament(population *p, entity *exclude)
{
    int k;
    entity *winner = NULL;
    for (k = 0; k < 2; ++k) {
        entity *e;
        do {
            e = p->entity_iarray[draw(run(p)->rng, p->orig_size)];
        } while (e == exclude);
        if (!winner || e->fitness > winner->fitness) winner = e;
    }
    return winner;
}

static boolean pair(population *p, entity **a, entity **b)
{
    if (p->select_state++ >= 12) return TRUE;
    *a = tournament(p, NULL);
    *b = tournament(p, *a);
    return FALSE;
}

static boolean single(population *p, entity **a)
{
    if (p->select_state++ >= 8) return TRUE;
    *a = tournament(p, NULL);
    return FALSE;
}

static void cuts(context *c, int *lo, int *hi)
{
    int a = draw(c->rng, c->n), b = draw(c->rng, c->n - 1);
    if (b >= a) ++b;
    *lo = a < b ? a : b;
    *hi = a < b ? b : a;
}

/* Preserve the inclusive segment, filling cyclically from the second parent. */
static void order(int *child, const int *a, const int *b, int n, int lo, int hi)
{
    int used[LIMIT] = {0}, i, pos = hi + 1;
    for (i = lo; i <= hi; ++i) {
        child[i] = a[i];
        used[a[i]] = 1;
    }
    for (i = 0; i < n; ++i) {
        int v = b[(hi + 1 + i) % n];
        if (!used[v]) child[pos++ % n] = v;
    }
}

static void reverse_segment(int *a, int lo, int hi)
{
    while (lo < hi) {
        int tmp = a[lo];
        a[lo++] = a[hi];
        a[hi--] = tmp;
    }
}

static void invert(population *p, entity *parent, entity *child)
{
    int lo, hi;
    cuts(run(p), &lo, &hi);
    memcpy(genes(child), genes(parent), run(p)->n * sizeof(int));
    reverse_segment(genes(child), lo, hi);
}

static void cross(population *p, entity *a, entity *b, entity *x, entity *y)
{
    int lo, hi;
    context *c = run(p);
    cuts(c, &lo, &hi);
    order(genes(x), genes(a), genes(b), c->n, lo, hi);
    order(genes(y), genes(b), genes(a), c->n, lo, hi);
}

void permutation_checks(void)
{
    int a[] = {0,1,2,3,4,5}, b[] = {2,5,0,4,3,1}, child[6];
    int expected[] = {0,4,2,3,1,5};
    order(child, a, b, 6, 2, 3);
    if (memcmp(child, expected, sizeof child)) die("Invalid order crossover");
    reverse_segment(child, 0, 5);
    if (child[0] != 5 || child[5] != 0) die("Invalid inversion");
    reverse_segment(child, 0, 5);
    if (memcmp(child, expected, sizeof child)) die("Inversion did not round-trip");
}

static boolean keep_running(int generation, population *p)
{
    (void)generation;
    return run(p)->out->timing->count < TSP_DEADLINES;
}

void genetic(graph g, int n, uint32_t seed, int greedy, result *r, timeline *timing)
{
    context c = {ga_mt19937_create(seed), g, n, greedy, r};
    population *p;
    if (!c.rng) die("MT19937 allocation failed");
    memset(r, 0, sizeof *r);
    r->best.cost = -1;
    r->timing = timing;
    p = ga_genesis_integer(POP, 1, n, timing ? keep_running : NULL,
                           NULL, NULL, NULL, score_route,
                           seed_route, NULL, single, pair, invert, cross, NULL, &c);
    if (!p) die("Population allocation failed");
    ga_population_set_parameters(p, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_SURVIVE,
                                 0.75, 0.25, 0);
    ga_evolution(p, timing ? 1000000 : TRIAL / POP - 1);
    if (!timing && r->evaluations != TRIAL) die("Incorrect GA evaluation budget");
    ga_extinction(p);
    ga_mt19937_destroy(c.rng);
}
