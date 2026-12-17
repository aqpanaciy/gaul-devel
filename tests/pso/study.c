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

enum { COUNT = 40, MAX_COUNT = 80, MAX_DIM = 20, BUDGET = 20000, LONG_BUDGET = 200000 };
enum { STOP, KEEP, REFLECT, DAMP };
static const double limit = 5.0, vmax = 2.0, target = 1e-6;

typedef struct {
    int dim, function, seeded, calls, hit, count, timed, recorded, best_de;
    int policy, repairs, budget;
    double c1, c2, cap, clock_start, last, scale[MAX_DIM];
    struct {
        int calls, hit;
        double best, last, point[MAX_DIM];
    } snapshots[3];
    double initial[MAX_COUNT][MAX_DIM], point[MAX_DIM];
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

enum { SPHERE, ROSENBROCK, RASTRIGIN, ACKLEY, ELLIPSOID, SHIFTED, NEAR_BOX, FACE };
static const int deadlines[] = {1, 5, 20};

static void prepare(trial *t)
{
    int j;
    for (j = 0; j < t->dim; ++j)
        t->scale[j] = pow(1e6, (double)j / (t->dim - 1));
}

static double objective(const trial *t, const double *x)
{
    const double tau = 6.283185307179586;
    double z[MAX_DIM], sum = 0, value = 0, wave = 0;
    int j;
    for (j = 0; j < t->dim; ++j) {
        CHECK(x[j] >= -limit && x[j] <= limit);
        z[j] = x[j];
        if (t->function == SHIFTED) z[j] -= j % 2 ? -1.25 : 1.25;
        if (t->function == NEAR_BOX) z[j] -= j % 2 ? -4.95 : 4.95;
        if (t->function == FACE) z[j] -= j < t->dim/2 ? (j % 2 ? -5 : 5) : 0;
        sum += z[j];
    }
    /* Householder reflection followed by a sign flip on the first axis. */
    if (t->function == ELLIPSOID || t->function == SHIFTED) {
        for (j = 0; j < t->dim; ++j) z[j] -= 2*sum/t->dim;
        z[0] = -z[0];
    }
    for (j = 0; j < t->dim; ++j) {
        double v = z[j];
        switch (t->function) {
        case NEAR_BOX: case FACE: case SPHERE: value += v*v; break;
        case ROSENBROCK:
            if (j + 1 < t->dim) {
                double a = z[j+1] - v*v, b = 1.0 - v;
                value += 100.0*a*a + b*b;
            }
            break;
        case RASTRIGIN:
        case SHIFTED: value += v*v + 10*(1-cos(tau*v)); break;
        case ACKLEY:
            value += v*v;
            wave += cos(tau*v);
            break;
        case ELLIPSOID: value += t->scale[j]*v*v; break;
        }
    }
    if (t->function == ACKLEY)
        return -20*expm1(-0.2*sqrt(value/t->dim)) - exp(1.0)*expm1(wave/t->dim - 1);
    return value;
}

/* A score exactly on the deadline counts. A later one cannot enter it. */
static void snapshot(trial *t, double elapsed)
{
    while (t->recorded < 3 && elapsed > deadlines[t->recorded]*0.001) {
        int k = t->recorded++;
        t->snapshots[k].calls = t->calls;
        t->snapshots[k].hit = t->hit;
        t->snapshots[k].best = t->best;
        t->snapshots[k].last = t->last;
        memcpy(t->snapshots[k].point, t->point, t->dim * sizeof(double));
    }
    t->last = elapsed;
}

static double evaluate(trial *t, const double *x)
{
    double value = objective(t, x);
    if (t->timed) snapshot(t, seconds() - t->clock_start);
    ++t->calls;
    CHECK(t->timed || t->calls <= t->budget);
    if (value < t->best) {
        t->best = value;
        memcpy(t->point, x, t->dim * sizeof(double));
        if (!t->hit && value <= target) t->hit = t->calls;
    }
    if (t->calls == t->count) t->start = t->best;
    if (t->calls == 2000) t->at2000 = t->best;
    if (t->calls == 10000) t->at10000 = t->best;
    if (t->budget == LONG_BUDGET &&
        (t->calls == BUDGET || t->calls == 100000 || t->calls == LONG_BUDGET)) {
        int j;
        printf("%d,%.17g,%.17g,%d,%d,", t->calls, t->start, t->best, t->hit, t->repairs);
        for (j = 0; j < t->dim; ++j) printf("%s%.17g", j ? " " : "", t->point[j]);
        putchar('\n');
    }
    return value;
}

static double bound(double x, double cap)
{
    return x < -cap ? -cap : x > cap ? cap : x;
}

static void move_axis(trial *t, double *x, double *v, double personal, double global,
                      double r1, double r2)
{
    double next;
    *v = bound(0.7298 * *v + t->c1*r1*(personal - *x)
                           + t->c2*r2*(global - *x), t->cap);
    next = *x + *v;
    *x = bound(next, limit);
    if (*x == next) return;
    ++t->repairs;
    if (t->policy == STOP) *v = 0;
    else if (t->policy != KEEP) {
        /* Long runs cap velocity at half the box width or less. */
        *x = 2 * *x - next;
        *v *= t->policy == REFLECT ? -1.0 : -0.5;
    }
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
    particle particles[MAX_COUNT];
    double global[MAX_DIM];
    int i, j;
    for (i = 0; i < t->count; ++i) {
        particle *p = &particles[i];
        memcpy(p->x, t->initial[i], t->dim * sizeof(double));
        for (j = 0; j < t->dim; ++j) p->v[j] = vmax*(2*uniform(rng) - 1);
        p->error = DBL_MAX;
        remember(p, evaluate(t, p->x), t->dim);
    }
    while (t->timed ? t->recorded < 3 : t->calls < t->budget) {
        /* Improvements in this sweep only guide the next sweep. */
        memcpy(global, t->point, t->dim * sizeof(double));
        for (i = 0; i < t->count; ++i) {
            particle *p = &particles[i];
            for (j = 0; j < t->dim; ++j) {
                double r1 = uniform(rng);
                double r2 = uniform(rng);
                move_axis(t, &p->x[j], &p->v[j], p->personal[j], global[j], r1, r2);
            }
            remember(p, evaluate(t, p->x), t->dim);
        }
    }
    for (i = 0; i < t->count; ++i)
        CHECK(particles[i].error >= t->best);
}

static boolean seed_de(population *pop, entity *e)
{
    trial *t = ga_population_get_data(pop);
    CHECK(t->seeded < t->count);
    memcpy(e->chromosome[0], t->initial[t->seeded++], t->dim * sizeof(double));
    return TRUE;
}

static boolean score_de(population *pop, entity *e)
{
    trial *t = ga_population_get_data(pop);
    double *x = e->chromosome[0];
    int j;
    for (j = 0; j < t->dim; ++j) {
        double original = x[j];
        x[j] = bound(original, limit);
        if (original != x[j]) ++t->repairs;
    }
    e->fitness = -evaluate(t, x);
    return TRUE;
}

static boolean continue_de(int generation, population *pop)
{
    trial *t = ga_population_get_data(pop);
    (void)generation;
    return t->recorded < 3;
}

static void differential(trial *t, unsigned seed)
{
    population *pop;
    random_seed(seed);
    pop = ga_genesis_double(t->count, 1, t->dim, t->timed ? continue_de : NULL, NULL, NULL, NULL,
                            score_de, seed_de, NULL, NULL, NULL, NULL, NULL, NULL, t);
    CHECK(pop);
    ga_population_set_differentialevolution_parameters(pop,
        t->best_de ? GA_DE_STRATEGY_BEST : GA_DE_STRATEGY_RAND,
        GA_DE_CROSSOVER_EXPONENTIAL, 1, 0.5, 0.5, 0.8);
    if (t->timed) ga_differentialevolution(pop, 10000000);
    else CHECK(ga_differentialevolution(pop, t->budget/t->count - 1) == t->budget/t->count - 1);
    CHECK(t->seeded == t->count);
    CHECK(ga_get_entity_from_rank(pop, 0)->fitness == -t->best);
    ga_extinction(pop);
}

static void contract(void)
{
    trial t = {0};
    particle p = {0};
    double x = 4.5, v = 10;
    t.budget = BUDGET;
    t.c1 = t.c2 = 1.49618;
    t.cap = vmax;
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
    t.function = 1;
    p.x[0] = p.x[1] = 1;
    CHECK(evaluate(&t, p.x) == 0 && t.hit == 4);
    move_axis(&t, &x, &v, x, x, 0, 0);
    CHECK(x == 5 && v == 0);
    move_axis(&t, &x, &v, x, x, 0.5, 0.5);
    CHECK(x == 5 && v == 0);
    x = -4.5;
    move_axis(&t, &x, &v, -5, -5, 0.9, 0.9);
    CHECK(x == -5 && v == 0);
    x = 0;
    move_axis(&t, &x, &v, 0, 5, 0, 0.9);
    CHECK(x == 2 && v == 2);
    x = v = 0;
    move_axis(&t, &x, &v, 2, -1, 0.5, 0.25);
    CHECK(fabs(v - 1.122135) < 1e-12 && x == v);
    for (t.policy = STOP; t.policy <= DAMP; ++t.policy) {
        int sign;
        for (sign = -1; sign <= 1; sign += 2) {
            int before = t.repairs;
            x = 3*sign;
            v = 10*sign;
            move_axis(&t, &x, &v, x, x, 0, 0);
            CHECK(x == 5*sign && v == 2*sign && t.repairs == before);
            v = 10*sign;
            move_axis(&t, &x, &v, x, x, 0, 0);
            CHECK(x == (t.policy <= KEEP ? 5 : 3)*sign && t.repairs == before+1);
            CHECK(v == (t.policy == STOP ? 0 : t.policy == KEEP ? 2 :
                        t.policy == REFLECT ? -2 : -1)*sign);
        }
    }
    t.dim = 10;
    prepare(&t);
    for (t.function = SPHERE; t.function <= FACE; ++t.function) {
        int j;
        for (j = 0; j < t.dim; ++j)
            p.x[j] = t.function == FACE ? (j < 5 ? (j % 2 ? -5 : 5) : 0) :
                     t.function == NEAR_BOX ? (j % 2 ? -4.95 : 4.95) :
                     t.function == SHIFTED ? (j % 2 ? -1.25 : 1.25) :
                     t.function == ROSENBROCK ? 1 : 0;
        CHECK(objective(&t, p.x) == 0);
    }
    snapshot(&t, 0.001);
    CHECK(!t.recorded);
    snapshot(&t, 0.006);
    CHECK(t.recorded == 2 && t.snapshots[0].last == 0.001);
    snapshot(&t, 0.021);
    CHECK(t.recorded == 3 && t.snapshots[2].last == 0.006);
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
    t.count = COUNT;
    t.budget = BUDGET;
    t.c1 = t.c2 = 1.49618;
    t.cap = vmax;
    if (argc == 10 || argc == 11) {
        t.timed = !strcmp(argv[5], "--time");
        if (argc == 11) {
            const char *policies[] = {"stop", "keep", "reflect", "damp"};
            CHECK(!strcmp(argv[5], "--long"));
            while (t.policy <= DAMP && strcmp(argv[10], policies[t.policy])) ++t.policy;
            CHECK(t.policy <= DAMP && (!t.policy || !strcmp(argv[1], "pso")));
            t.budget = LONG_BUDGET;
        } else CHECK(t.timed || !strcmp(argv[5], "--fixed"));
        t.count = atoi(argv[6]);
        t.c1 = atof(argv[7]);
        t.c2 = atof(argv[8]);
        t.cap = atof(argv[9]);
        CHECK(t.count >= 6 && t.count <= MAX_COUNT && BUDGET % t.count == 0);
        CHECK(t.c1 > 0 && t.c1 <= 4 && t.c2 > 0 && t.c2 <= 4 && t.cap >= 0);
        if (t.budget == LONG_BUDGET) CHECK(t.cap > 0 && t.cap <= limit);
        if (!t.cap) t.cap = DBL_MAX;
    } else CHECK(argc == 5);
    t.best_de = !strcmp(argv[1], "best");
    CHECK(t.best_de || !strcmp(argv[1], "de") || !strcmp(argv[1], "pso"));
    {
        const char *names[] = {"sphere", "rosenbrock", "rastrigin", "ackley",
                               "ellipsoid", "shifted", "nearbox", "face"};
        while (t.function <= FACE && strcmp(names[t.function], argv[2])) ++t.function;
        CHECK(t.function <= FACE);
    }
    t.dim = atoi(argv[3]);
    seed = atoi(argv[4]);
    CHECK(t.dim >= 2 && t.dim <= MAX_DIM && seed >= 0 && seed <= 60);
    t.best = DBL_MAX;
    prepare(&t);
    start = t.clock_start = seconds();
    rng = ga_mt19937_create(seed);
    CHECK(rng);
    for (i = 0; i < t.count; ++i)
        for (j = 0; j < t.dim; ++j)
            t.initial[i][j] = limit*(2*uniform(rng) - 1);
    if (!strcmp(argv[1], "pso")) swarm(&t, rng);
    else differential(&t, seed);
    ga_mt19937_destroy(rng);
    elapsed = seconds() - start;
    if (t.timed) {
        CHECK(t.recorded == 3);
        for (i = 0; i < 3; ++i) {
            printf("%d,%d,%.17g,%d,%.3f,%.3f,", deadlines[i], t.snapshots[i].calls,
                   t.snapshots[i].best, t.snapshots[i].hit,
                   t.snapshots[i].last*1e6, elapsed*1e6);
            if (t.snapshots[i].calls)
                for (j = 0; j < t.dim; ++j)
                    printf("%s%.17g", j ? " " : "", t.snapshots[i].point[j]);
            putchar('\n');
        }
        return 0;
    }
    CHECK(t.calls == t.budget && t.best == objective(&t, t.point));
    if (t.budget == LONG_BUDGET) return 0;
    printf("%.17g,%.17g,%.17g,%.17g,%d,%d,%.3f,%ld,",
           t.start, t.at2000, t.at10000, t.best, t.hit, t.calls, elapsed*1e6, peak_kib());
    for (j = 0; j < t.dim; ++j) printf("%s%.17g", j ? " " : "", t.point[j]);
    putchar('\n');
    return 0;
}
