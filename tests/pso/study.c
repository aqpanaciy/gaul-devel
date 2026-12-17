/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Isolated synchronous global-best swarm and GAUL DE comparison. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <gaul.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { COUNT = 40, MAX_DIM = 20, BUDGET = 20000 };
static const double limit = 5.0, vmax = 2.0, target = 1e-6;

typedef struct {
    int dim, banana, seeded, calls, hit;
    double initial[COUNT][MAX_DIM], point[MAX_DIM];
    double best, start, at2000, at10000;
} trial;

typedef struct {
    double x[MAX_DIM], v[MAX_DIM], personal[MAX_DIM], error;
} particle;

static void check(int ok, int line)
{
    if (!ok) {
        fprintf(stderr, "Swarm study check failed at line %d\n", line);
        exit(EXIT_FAILURE);
    }
}
#define CHECK(x) check(!!(x), __LINE__)

static double seconds(void)
{
#ifdef _WIN32
    LARGE_INTEGER tick, frequency;
    CHECK(QueryPerformanceFrequency(&frequency) && QueryPerformanceCounter(&tick));
    return (double)tick.QuadPart / frequency.QuadPart;
#else
    struct timespec t;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &t) == 0);
    return t.tv_sec + 1e-9 * t.tv_nsec;
#endif
}

/* Read the process high-water mark after the timed section. */
static long peak_kib(void)
{
#ifdef __linux__
    char line[160];
    long value = -1;
    FILE *f = fopen("/proc/self/status", "r");
    if (f) {
        while (fgets(line, sizeof line, f))
            if (sscanf(line, "VmHWM: %ld", &value) == 1) break;
        fclose(f);
    }
    return value;
#else
    return -1;
#endif
}

static double uniform(ga_mt19937 *rng)
{
    double x;
    CHECK(ga_mt19937_uniform(rng, &x));
    return x;
}

static double objective(const trial *t, const double *x)
{
    int j;
    double value = 0;
    for (j = 0; j < t->dim; ++j) {
        CHECK(x[j] >= -limit && x[j] <= limit);
        if (!t->banana) value += x[j] * x[j];
        else if (j + 1 < t->dim) {
            double a = x[j+1] - x[j]*x[j], b = 1.0 - x[j];
            value += 100.0*a*a + b*b;
        }
    }
    return value;
}

static double evaluate(trial *t, const double *x)
{
    double value = objective(t, x);
    CHECK(++t->calls <= BUDGET);
    if (value < t->best) {
        t->best = value;
        memcpy(t->point, x, t->dim * sizeof(double));
        if (!t->hit && value <= target) t->hit = t->calls;
    }
    if (t->calls == COUNT) t->start = t->best;
    if (t->calls == 2000) t->at2000 = t->best;
    if (t->calls == 10000) t->at10000 = t->best;
    return value;
}

static double bound(double x, double cap)
{
    return x < -cap ? -cap : x > cap ? cap : x;
}

static void move_axis(double *x, double *v, double personal, double global,
                      double r1, double r2)
{
    double next;
    *v = bound(0.7298 * *v + 1.49618*r1*(personal - *x)
                           + 1.49618*r2*(global - *x), vmax);
    next = *x + *v;
    *x = bound(next, limit);
    if (*x != next) *v = 0;
}

static void remember(particle *p, double error, int dim)
{
    if (error < p->error) {
        p->error = error;
        memcpy(p->personal, p->x, dim * sizeof(double));
    }
}

static void swarm(trial *t, ga_mt19937 *rng)
{
    particle particles[COUNT];
    double global[MAX_DIM];
    int i, j;
    for (i = 0; i < COUNT; ++i) {
        particle *p = &particles[i];
        memcpy(p->x, t->initial[i], t->dim * sizeof(double));
        for (j = 0; j < t->dim; ++j) p->v[j] = vmax*(2*uniform(rng) - 1);
        p->error = DBL_MAX;
        remember(p, evaluate(t, p->x), t->dim);
    }
    while (t->calls < BUDGET) {
        /* Improvements in this sweep only guide the next sweep. */
        memcpy(global, t->point, t->dim * sizeof(double));
        for (i = 0; i < COUNT; ++i) {
            particle *p = &particles[i];
            for (j = 0; j < t->dim; ++j) {
                double r1 = uniform(rng);
                double r2 = uniform(rng);
                move_axis(&p->x[j], &p->v[j], p->personal[j], global[j], r1, r2);
            }
            remember(p, evaluate(t, p->x), t->dim);
        }
    }
    for (i = 0; i < COUNT; ++i)
        CHECK(particles[i].error >= t->best);
}

static boolean seed_de(population *pop, entity *e)
{
    trial *t = ga_population_get_data(pop);
    CHECK(t->seeded < COUNT);
    memcpy(e->chromosome[0], t->initial[t->seeded++], t->dim * sizeof(double));
    return TRUE;
}

static boolean score_de(population *pop, entity *e)
{
    trial *t = ga_population_get_data(pop);
    double *x = e->chromosome[0];
    int j;
    for (j = 0; j < t->dim; ++j) x[j] = bound(x[j], limit);
    e->fitness = -evaluate(t, x);
    return TRUE;
}

static void differential(trial *t, unsigned seed)
{
    population *pop;
    random_seed(seed);
    pop = ga_genesis_double(COUNT, 1, t->dim, NULL, NULL, NULL, NULL,
                            score_de, seed_de, NULL, NULL, NULL, NULL, NULL, NULL, t);
    CHECK(pop);
    ga_population_set_differentialevolution_parameters(pop, GA_DE_STRATEGY_RAND,
        GA_DE_CROSSOVER_EXPONENTIAL, 1, 0.5, 0.5, 0.8);
    CHECK(ga_differentialevolution(pop, BUDGET/COUNT - 1) == BUDGET/COUNT - 1);
    CHECK(t->seeded == COUNT);
    CHECK(ga_get_entity_from_rank(pop, 0)->fitness == -t->best);
    ga_extinction(pop);
}

static void contract(void)
{
    trial t = {0};
    particle p = {0};
    double x = 4.5, v = 10;
    t.dim = 2;
    t.best = p.error = DBL_MAX;
    CHECK(objective(&t, p.x) == 0);
    p.x[0] = 3;
    p.x[1] = 4;
    remember(&p, evaluate(&t, p.x), 2);
    p.x[0] = -3;
    remember(&p, evaluate(&t, p.x), 2);
    p.x[0] = -5;
    remember(&p, evaluate(&t, p.x), 2);
    CHECK(t.best == 25 && p.error == 25 && p.personal[0] == 3 && t.point[0] == 3);
    t.banana = 1;
    p.x[0] = p.x[1] = 1;
    CHECK(evaluate(&t, p.x) == 0 && t.hit == 4);
    move_axis(&x, &v, x, x, 0, 0);
    CHECK(x == 5 && v == 0);
    move_axis(&x, &v, x, x, 0.5, 0.5);
    CHECK(x == 5 && v == 0);
    x = -4.5;
    move_axis(&x, &v, -5, -5, 0.9, 0.9);
    CHECK(x == -5 && v == 0);
    x = 0;
    move_axis(&x, &v, 0, 5, 0, 0.9);
    CHECK(x == 2 && v == 2);
    x = v = 0;
    move_axis(&x, &v, 2, -1, 0.5, 0.25);
    CHECK(fabs(v - 1.122135) < 1e-12 && x == v);
}

int main(int argc, char **argv)
{
    trial t = {0};
    ga_mt19937 *rng;
    int i, j, seed;
    double start, elapsed;
    if (argc == 2 && !strcmp(argv[1], "--check")) {
        contract();
        return 0;
    }
    CHECK(argc == 5 && (!strcmp(argv[1], "pso") || !strcmp(argv[1], "de")));
    t.banana = !strcmp(argv[2], "rosenbrock");
    CHECK(t.banana || !strcmp(argv[2], "sphere"));
    t.dim = atoi(argv[3]);
    seed = atoi(argv[4]);
    CHECK(t.dim >= 2 && t.dim <= MAX_DIM && seed >= 0 && seed < 30);
    t.best = DBL_MAX;
    start = seconds();
    rng = ga_mt19937_create(seed);
    CHECK(rng);
    for (i = 0; i < COUNT; ++i)
        for (j = 0; j < t.dim; ++j)
            t.initial[i][j] = limit*(2*uniform(rng) - 1);
    if (!strcmp(argv[1], "pso")) swarm(&t, rng);
    else differential(&t, seed);
    ga_mt19937_destroy(rng);
    elapsed = seconds() - start;
    CHECK(t.calls == BUDGET && t.best == objective(&t, t.point));
    printf("%.17g,%.17g,%.17g,%.17g,%d,%d,%.3f,%ld,",
           t.start, t.at2000, t.at10000, t.best, t.hit, t.calls, elapsed*1e6, peak_kib());
    for (j = 0; j < t.dim; ++j) printf("%s%.17g", j ? " " : "", t.point[j]);
    putchar('\n');
    return 0;
}
