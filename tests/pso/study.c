/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Isolated synchronous swarm and GAUL DE comparison. */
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

enum { COUNT = 40, MAX_COUNT = 80, MAX_DIM = 40, BUDGET = 20000, LONG_BUDGET = 200000 };
enum { FRESH = 1, RESUME, REBASE };
enum { COORDINATE = 1, SIMPLEX_SEARCH, HILL_SEARCH };
enum { GLOBAL_GUIDE, RING_GUIDE, GRID_GUIDE };
enum { COLLAPSE, SLOW_PROGRESS, NO_PROGRESS };
enum { STOP, KEEP, REFLECT, DAMP };
enum { OBSERVE = 1, ADAPT = 2, RESTART = 4 };
static const double limit = 5.0, vmax = 2.0, target = 1e-6;

typedef struct geometry_state geometry;

typedef struct {
    int calls;
    double elapsed, best, point[MAX_DIM];
    int resets, jumps, gains;
} race_mark;

enum { BASELINE, FRESH_START, KEEP_BEST, JUMP };

typedef struct {
    double rotation[MAX_DIM][MAX_DIM];
    race_mark marks[8];
    int method, time_index, eval_index, done, hill, simplex, time_only, lifts, caps;
    double hit_time, initial;
    int policy, progress, resets, jumps, gains, probing, pending;
    double anchor, saved, elite[MAX_DIM];
} race;

typedef struct {
    int dim, function, seeded, calls, hit, count, timed, recorded, best_de;
    geometry *shape;
    race *test;
    int policy, repairs, budget, controls;
    int experiment, topology, trigger, local, probes, gains;
    int block, skipped, improved_blocks, local_hits;
    int allocation, adaptive, ratio;
    int continuity, starts, overtakes;
    int switching, learning, joint;
    double inertia;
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

#include "geometry.h"

enum { SPHERE, ROSENBROCK, RASTRIGIN, ACKLEY, ELLIPSOID, SHIFTED, NEAR_BOX, FACE,
       GRIEWANK, SCHWEFEL };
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
    double z[MAX_DIM], sum = 0, value = 0, wave = 0, product = 1;
    int j;
    for (j = 0; j < t->dim; ++j) {
        CHECK(x[j] >= -limit && x[j] <= limit);
        z[j] = x[j];
        if (t->function == SHIFTED) z[j] -= j % 2 ? -1.25 : 1.25;
        if (t->function == NEAR_BOX) z[j] -= j % 2 ? -4.95 : 4.95;
        if (t->function == FACE) z[j] -= j < t->dim/2 ? (j % 2 ? -5 : 5) : 0;
        sum += z[j];
    }
    if (t->test && t->function == ELLIPSOID) {
        int k;
        for (j = 0; j < t->dim; ++j) {
            double y = 0;
            for (k = 0; k < t->dim; ++k) y += t->test->rotation[j][k]*x[k];
            z[j] = y;
        }
    } else if (t->function == ELLIPSOID || t->function == SHIFTED) {
        /* Original reflection followed by a sign flip on the first axis. */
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
        case GRIEWANK:
            v *= 120;
            value += v*v/4000;
            product *= cos(v/sqrt(j+1.0));
            break;
        case SCHWEFEL:
            v *= 100;
            value += 418.9828872724337 - v*sin(sqrt(fabs(v)));
            break;
        }
    }
    if (t->function == GRIEWANK) return value+(1-product);
    if (t->function == SCHWEFEL) return fmax(0, value);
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

static const int race_calls[] = {50000, 100000, 200000, 500000};
static const double race_times[] = {0.025, 0.100, 0.250, 0.500};

static void record_mark(trial *t, int index)
{
    race *r = t->test;
    race_mark *m = &r->marks[index];
    m->calls = t->calls;
    m->elapsed = t->last;
    m->best = t->best;
    m->resets = r->resets;
    m->jumps = r->jumps;
    m->gains = r->gains;
    if (r->saved < m->best) {
        m->best = r->saved;
        memcpy(m->point, r->elite, t->dim*sizeof(double));
    } else memcpy(m->point, t->point, t->dim*sizeof(double));
}

static double evaluate(trial *t, const double *x)
{
    double value = objective(t, x);
    race *r = t->test;
    if (r && !r->done) {
        double elapsed = seconds()-t->clock_start;
        while (r->time_index < 4 && elapsed > race_times[r->time_index])
            record_mark(t, 4+r->time_index++);
        t->last = elapsed;
        if (r->pending) {
            ++r->resets;
            r->pending = 0;
        }
        if (r->probing) {
            ++r->jumps;
            if (value < t->best) ++r->gains;
        }
    }
    if (t->timed) snapshot(t, seconds() - t->clock_start);
    ++t->calls;
    CHECK(t->timed || t->calls <= t->budget);
    if (value < t->best) {
        t->best = value;
        memcpy(t->point, x, t->dim * sizeof(double));
        if (!t->hit && value <= target) t->hit = t->calls;
    }
    if (t->calls == t->count) t->start = t->best;
    if (r && !r->done) {
        if (r->policy && t->best < r->anchor*(1-1e-6)) {
            r->anchor = t->best;
            r->progress = t->calls;
        }
        if (t->calls == t->count) r->initial = t->best;
        if (t->hit) r->hit_time = t->last;
        while (r->eval_index < 4 && (t->hit || t->calls == race_calls[r->eval_index]))
            record_mark(t, r->eval_index++);
        if (t->hit)
            while (r->time_index < 4) record_mark(t, 4+r->time_index++);
        r->done = r->time_index == 4 && (r->time_only || r->eval_index == 4);
    }
    if (t->calls == 2000) t->at2000 = t->best;
    if (t->calls == 10000) t->at10000 = t->best;
    if (!t->controls && t->budget == LONG_BUDGET &&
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
    *v = bound(t->inertia * *v + t->c1*r1*(personal - *x)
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

/* Root mean squared distance from the centroid per axis, in box widths. */
static double spread(const trial *t, const particle *particles)
{
    double centre[MAX_DIM] = {0}, sum = 0;
    int i, j;
    for (i = 0; i < t->count; ++i)
        for (j = 0; j < t->dim; ++j) centre[j] += particles[i].x[j];
    for (j = 0; j < t->dim; ++j) centre[j] /= t->count;
    for (i = 0; i < t->count; ++i)
        for (j = 0; j < t->dim; ++j) {
            double diff = particles[i].x[j] - centre[j];
            sum += diff*diff;
        }
    return sqrt(sum/(t->count*t->dim))/(2*limit);
}

static double feedback(double diversity)
{
    return 0.86 - 0.24 * (diversity >= 0.1 ? 1 : diversity / 0.1);
}

static int stalled(double previous, double best, double diversity)
{
    return best > target && diversity < 0.001 && previous-best <= 0.0001*previous;
}

/* Protect the first best particle even if all personal records tie. */
static void mark_worst(const trial *t, const particle *particles, int *reset)
{
    int i, k, elite = 0;
    for (i = 1; i < t->count; ++i)
        if (particles[i].error < particles[elite].error) elite = i;
    CHECK(particles[elite].error == t->best);
    for (k = 0; k < t->count/4; ++k) {
        int worst = -1;
        for (i = 0; i < t->count; ++i)
            if (i != elite && !reset[i] &&
                (worst < 0 || particles[i].error > particles[worst].error)) worst = i;
        CHECK(worst >= 0);
        reset[worst] = 1;
    }
}

typedef struct {
    int first, events, resets;
    double first_error, first_spread, after, previous;
} monitor;

static int signal_restart(const trial *t, double previous, double diversity)
{
    if (t->trigger == SLOW_PROGRESS)
        return t->best > target && previous-t->best <= 0.01*previous;
    if (t->trigger == NO_PROGRESS)
        return t->best > target && t->best == previous;
    return stalled(previous, t->best, diversity);
}

static void observe(trial *t, particle *particles, monitor *m, int *reset)
{
    int sweep = (t->calls - (t->block ? t->probes : 0))/t->count - 1;
    int report = t->calls == BUDGET || t->calls == 100000 || t->calls == LONG_BUDGET;
    double diversity;
    int j;
    if (t->allocation) report = t->calls == LONG_BUDGET ||
        (t->budget > LONG_BUDGET && (t->calls == 500000 || t->calls == t->budget));
    if (sweep % 10 && !report && t->calls != m->first+t->count) return;
    diversity = spread(t, particles);
    if (m->first && t->calls == m->first+t->count) m->after = diversity;
    if (report && !t->test) {
        if (t->switching) putchar(',');
        if (t->shape) geometry_report(t->shape);
        if (t->continuity) printf("%d,%d,", t->starts, t->overtakes);
        if (t->block || t->allocation) printf("%d,%d,%d,", t->skipped, t->improved_blocks, t->local_hits);
        if (t->experiment) printf("%d,%d,", t->probes, t->gains);
        printf("%d,%.17g,%.17g,%d,%d,%.17g,%.17g,%d,%d,%d,%.17g,%.17g,%.17g,",
               t->calls, t->start, t->best, t->hit, t->repairs, diversity,
               t->inertia, m->events, m->resets, m->first, m->first_error,
               m->first_spread, m->after);
        for (j = 0; j < t->dim; ++j) printf("%s%.17g", j ? " " : "", t->point[j]);
        putchar('\n');
    }
    if (sweep % 10) return;
    if (t->controls & ADAPT) t->inertia = feedback(diversity);
    if (sweep % 100) return;
    if (sweep && signal_restart(t, m->previous, diversity)) {
        if (m->events == 0) {
            m->first = t->calls;
            m->first_error = t->best;
            m->first_spread = diversity;
        }
        ++m->events;
        if (t->controls & RESTART) {
            mark_worst(t, particles, reset);
            ++m->resets;
        }
    }
    m->previous = t->best;
}

/* The experiment fixes the selected profile at 20 particles. */
static int guide_index(const particle *particles, int topology, int i)
{
    int neighbours[4], k, best = i;
    if (topology == RING_GUIDE) {
        neighbours[0] = (i+19)%20;
        neighbours[1] = (i+1)%20;
    } else {
        /* Four rows of five, with periodic boundaries in both directions. */
        neighbours[0] = i/5*5 + (i+4)%5;
        neighbours[1] = i/5*5 + (i+1)%5;
        neighbours[2] = (i+15)%20;
        neighbours[3] = (i+5)%20;
    }
    for (k = 0; k < (topology == RING_GUIDE ? 2 : 4); ++k) {
        int n = neighbours[k];
        if (particles[n].error < particles[best].error) best = n;
    }
    return best;
}

typedef struct {
    int axis;
    double step[MAX_DIM];
} search_state;

/* Use paired probes from the same centre.
 * The next coordinate sees the better of both probes and the incumbent. */
static void coordinate_search(trial *t, search_state *state)
{
    double x[MAX_DIM];
    int k;
    for (k = 0; k < (t->block ? t->block : t->count)/2; ++k) {
        int j = state->axis;
        double centre = t->point[j], old = t->best, step = state->step[j];
        memcpy(x, t->point, t->dim * sizeof(double));
        x[j] = bound(centre+step, limit);
        evaluate(t, x);
        x[j] = bound(centre-step, limit);
        evaluate(t, x);
        t->probes += 2;
        if (t->best < old) {
            ++t->gains;
            state->step[j] = fmin(1.0, 1.2*step);
        } else state->step[j] = fmax(1e-10, 0.5*step);
        state->axis = (j+1)%t->dim;
    }
}

static void swarm_sweep(trial *t, particle *particles, ga_mt19937 *rng, int *reset)
{
    double global[MAX_DIM], guides[20][MAX_DIM];
    int i, j;
    /* Improvements in this sweep only guide the next sweep. */
    if (t->topology) {
        for (i = 0; i < t->count; ++i) {
            int best = guide_index(particles, t->topology, i);
            memcpy(guides[i], particles[best].personal, t->dim * sizeof(double));
        }
    }
    memcpy(global, t->point, t->dim * sizeof(double));
    for (i = 0; i < t->count; ++i) {
        particle *p = &particles[i];
        const double *guide = t->topology ? guides[i] : global;
        for (j = 0; j < t->dim; ++j) {
            double r1 = uniform(rng);
            double r2 = uniform(rng);
            if (reset[i]) {
                /* Reuse the two scheduled draws and the regular evaluation slot. */
                p->x[j] = limit*(2*r1 - 1);
                p->v[j] = vmax*(2*r2 - 1);
            } else move_axis(t, &p->x[j], &p->v[j], p->personal[j], guide[j], r1, r2);
        }
        if (reset[i]) p->error = DBL_MAX;
        reset[i] = 0;
        remember(p, evaluate(t, p->x), t->dim);
    }
}

typedef struct {
    particle *particles;
    ga_mt19937 *rng;
    int *reset;
    monitor *progress;
    double before;
    struct joint_state *joint;
} exchange;

typedef struct {
    trial *run;
    exchange *bridge;
    double *test_path;
    int end, axis, sign[MAX_DIM], failed[MAX_DIM];
    double step[MAX_DIM], radius;
} local_context;

/* The iteration hook lacks userdata. A sequential worker can temporarily
 * run Hill while Simplex is suspended, restoring its context on return. */
static local_context *active_local;

static void exchange_block(local_context *ctx);
static void joint_exchange(local_context *ctx);

static boolean continue_local(int iteration, entity *best)
{
    (void)iteration;
    (void)best;
    return active_local->run->calls < active_local->end;
}

static boolean score_local(population *pop, entity *candidate)
{
    local_context *ctx = ga_population_get_data(pop);
    trial *t = ctx->run;
    double *x = candidate->chromosome[0], previous = t->best;
    int i;
    /* One simplex iteration can request multiple evaluations. Suppress
     * the remainder once the prefix is complete, then stop at the hook. */
    if (t->calls >= ctx->end) {
        CHECK(t->local == SIMPLEX_SEARCH);
        candidate->fitness = -DBL_MAX;
        ++t->skipped;
        return FALSE;
    }
    for (i = 0; i < t->dim; ++i) x[i] = bound(x[i], limit);
    if (ctx->test_path) {
        double *point = ctx->test_path + t->probes*t->dim;
        if (ctx->bridge) CHECK(memcmp(point, x, t->dim * sizeof(double)) == 0);
        else memcpy(point, x, t->dim * sizeof(double));
    }
    if (t->test && !t->test->done) {
        if (t->local == HILL_SEARCH) ++t->test->hill;
        else ++t->test->simplex;
    }
    candidate->fitness = -evaluate(t, x);
    ++t->probes;
    if (t->best < previous) ++t->gains;
    if (ctx->bridge && t->calls == ctx->end) {
        if (t->joint) joint_exchange(ctx);
        else exchange_block(ctx);
    }
    if (t->local == HILL_SEARCH && t->shape) {
        geometry_score(t->shape, x, t->best < previous);
    } else if (t->local == HILL_SEARCH) {
        int j = ctx->axis;
        if (t->best < previous) {
            ctx->failed[j] = 0;
            ctx->step[j] = fmin(1.0, ctx->step[j]*1.2);
        } else {
            ctx->sign[j] *= -1;
            if (++ctx->failed[j] == 2) {
                ctx->failed[j] = 0;
                ctx->step[j] = fmax(1e-10, ctx->step[j]*0.5);
            }
        }
    }
    return TRUE;
}

static boolean move_allele(population *pop, entity *parent, entity *child,
                           int chromosome, int axis)
{
    local_context *ctx = ga_population_get_data(pop);
    double *x = child->chromosome[0];
    CHECK(chromosome == 0 && axis >= 0 && axis < ctx->run->dim);
    if (ctx->run->shape) {
        geometry_propose(ctx->run->shape, parent->chromosome[0], x);
        return TRUE;
    }
    ctx->axis = axis;
    memcpy(x, parent->chromosome[0], ctx->run->dim * sizeof(double));
    x[axis] += ctx->sign[axis]*ctx->step[axis];
    return TRUE;
}

static void gaul_search(trial *t, local_context *ctx)
{
    double before = t->best;
    population *pop;
    entity *start;
    local_context *outer = active_local;
    CHECK(!outer || (t->joint && t->local == HILL_SEARCH && outer != ctx));
    ctx->run = t;
    ctx->end = t->calls + t->block;
    active_local = ctx;
    pop = ga_genesis_double(32, 1, t->dim, NULL, continue_local, NULL, NULL,
                            score_local, NULL, NULL, NULL, NULL, NULL, NULL, NULL, ctx);
    CHECK(pop);
    start = ga_get_free_entity(pop);
    memcpy(start->chromosome[0], t->point, t->dim * sizeof(double));
    start->fitness = -t->best;
    if (t->local == SIMPLEX_SEARCH) {
        ga_population_set_simplex_parameters(pop, t->dim, ctx->radius, NULL, NULL);
        ++t->starts;
        ga_simplex_double(pop, start, ctx->bridge ? t->budget : t->block);
        if (!ctx->bridge && t->best == before) ctx->radius = fmax(1e-10, ctx->radius*0.5);
    } else {
        ga_population_set_hillclimbing_parameters(pop, move_allele);
        CHECK(ga_next_ascent_hillclimbing(pop, start, t->block) == t->block);
    }
    CHECK(t->calls == ctx->end);
    ga_extinction(pop);
    active_local = outer;
}

static void inject_best(trial *t, particle *particles, double before)
{
    int i, elite = 0;
    for (i = 1; i < t->count; ++i)
        if (particles[i].error < particles[elite].error) elite = i;
    CHECK(particles[elite].error == before);
    if (t->best < before) {
        particle *p = &particles[elite];
        ++t->improved_blocks;
        memcpy(p->x, t->point, t->dim * sizeof(double));
        memset(p->v, 0, t->dim * sizeof(double));
        remember(p, t->best, t->dim);
    }
}

static void refine(trial *t, particle *particles, search_state *state, local_context *ctx)
{
    double before = t->best;
    int calls = t->calls, hit = t->hit;
    if (t->local <= COORDINATE) coordinate_search(t, state);
    else gaul_search(t, ctx);
    CHECK(t->calls-calls == (t->block ? t->block : t->count));
    if (!hit && t->hit) ++t->local_hits;
    inject_best(t, particles, before);
}

/* Suspend GAUL inside the last evaluation of a block. The callback has
 * already scored the candidate. Keep the entire solver frame alive while
 * PSO runs, including pending expansion, contraction or shrink operations. */
static void exchange_block(local_context *ctx)
{
    trial *t = ctx->run;
    exchange *e = ctx->bridge;
    double incumbent;
    int stop;
    if (t->hit > t->calls-t->block) ++t->local_hits;
    inject_best(t, e->particles, e->before);
    if (t->best == e->before) ctx->radius = fmax(1e-10, ctx->radius*0.5);
    if (t->calls == t->budget) return;
    observe(t, e->particles, e->progress, e->reset);
    incumbent = t->best;
    stop = t->calls + 4*t->block;
    while (t->calls < stop) {
        swarm_sweep(t, e->particles, e->rng, e->reset);
        observe(t, e->particles, e->progress, e->reset);
    }
    CHECK(t->calls == stop);
    if (t->best < incumbent) ++t->overtakes;
    e->before = t->best;
    /* Leave the cutoff at the current call to finish and rebuild. */
    ctx->end = t->calls;
    if (t->continuity == RESUME || (t->continuity == REBASE && t->best == incumbent))
        ctx->end += t->block;
}

/* Compare log error reductions per evaluation in the last two phases.
 * One local block follows 1, 4 or 9 swarm blocks. */
static int swarm_blocks(double start, double middle, double end, int blocks)
{
    double swarm_gain = log(fmax(start, 1e-30)) - log(fmax(middle, 1e-30));
    double local_gain = log(fmax(middle, 1e-30)) - log(fmax(end, 1e-30));
    if (local_gain*blocks > swarm_gain) return 1;
    if (local_gain*blocks < swarm_gain) return 9;
    return 4;
}

typedef struct {
    double simplex, hill;
    int previous, streak, trials;
} selector;

/* Both methods spend the same number of evaluations per block. */
static int next_method(selector *s, int method, double before, double after, int learning)
{
    double gain = before > 0 ? (before-after)/before : 0;
    double *reward = method == SIMPLEX_SEARCH ? &s->simplex : &s->hill;
    int other = method == SIMPLEX_SEARCH ? HILL_SEARCH : SIMPLEX_SEARCH;
    *reward = s->trials < 2 ? gain : 0.5*(*reward + gain);
    s->streak = method == s->previous ? s->streak+1 : 1;
    s->previous = method;
    ++s->trials;
    if (!learning || s->trials == 1 || s->streak >= 4 ||
        fabs(s->simplex - s->hill) <= 1e-12) return other;
    return s->simplex > s->hill ? SIMPLEX_SEARCH : HILL_SEARCH;
}

typedef struct joint_state {
    selector choice;
    local_context hill;
    int blocks, method;
    double start;
} joint_state;

/* Each trace record contains the completed cycle and cumulative Simplex
 * starts. Only past scores inform the next block and method choices. */
static void joint_result(trial *t, joint_state *j, double middle)
{
    if (!t->test) printf("%d:%c:%d:%.17g:%.17g:%.17g ", j->blocks,
           j->method == SIMPLEX_SEARCH ? 'S' : 'H', t->starts,
           j->start, middle, t->best);
    j->method = next_method(&j->choice, j->method, middle, t->best, t->learning);
    if (t->test && t->test->method == 1) j->method = HILL_SEARCH;
    if (t->test && t->test->done) t->budget = t->calls;
    if (t->adaptive) j->blocks = swarm_blocks(j->start, middle, t->best, j->blocks);
    j->start = t->best;
}

/* A checkpoint can end either a swarm sweep or a complete local block.
 * The swarm path already calls observe. Never interrupt a live solver. */
static void joint_checkpoint(trial *t, exchange *e)
{
    if (t->calls < t->budget && (t->calls == LONG_BUDGET || t->calls == 500000))
        observe(t, e->particles, e->progress, e->reset);
}

static int restart_due(const trial *t)
{
    return t->test && t->test->policy && t->calls-t->test->progress >= 10000;
}

/* Advance to the next Simplex call or the end of the run. The first
 * swarm phase includes initialisation. Incomplete cycles go to PSO. */
static void advance_to_simplex(trial *t, exchange *e)
{
    joint_state *j = e->joint;
    while (t->calls < t->budget) {
        int stop = (t->calls == t->count ? 0 : t->calls) + j->blocks*t->block;
        if (stop+t->block > t->budget) stop = t->budget;
        while (t->calls < stop) {
            swarm_sweep(t, e->particles, e->rng, e->reset);
            if ((t->test && t->test->done) || restart_due(t)) {
                stop = t->budget = t->calls;
                break;
            }
            if (t->calls < t->budget) observe(t, e->particles, e->progress, e->reset);
        }
        CHECK(t->calls == stop);
        e->before = t->best;
        if (stop == t->budget || j->method == SIMPLEX_SEARCH) break;
        t->local = HILL_SEARCH;
        refine(t, e->particles, NULL, &j->hill);
        joint_result(t, j, e->before);
        joint_checkpoint(t, e);
    }
    t->local = SIMPLEX_SEARCH;
}

static void joint_exchange(local_context *ctx)
{
    trial *t = ctx->run;
    exchange *e = ctx->bridge;
    double incumbent = t->best;
    if (t->hit > t->calls-t->block) ++t->local_hits;
    inject_best(t, e->particles, e->before);
    if (incumbent == e->before) ctx->radius = fmax(1e-10, ctx->radius*0.5);
    joint_result(t, e->joint, e->before);
    joint_checkpoint(t, e);
    advance_to_simplex(t, e);
    ctx->end = t->calls;
    if (t->calls < t->budget && t->best == incumbent) ctx->end += t->block;
}

static void joint_search(trial *t, exchange *e, local_context *simplex)
{
    joint_state j = {0};
    int i;
    j.start = t->best;
    j.blocks = 4;
    j.method = t->local;
    for (i = 0; i < t->dim; ++i) {
        j.hill.sign[i] = 1;
        j.hill.step[i] = 0.1;
    }
    e->joint = &j;
    if (t->joint == REBASE) simplex->bridge = e;
    advance_to_simplex(t, e);
    while (t->calls < t->budget) {
        if (simplex->bridge) {
            gaul_search(t, simplex);
        } else {
            refine(t, e->particles, NULL, simplex);
            joint_result(t, &j, e->before);
            joint_checkpoint(t, e);
            advance_to_simplex(t, e);
        }
    }
    CHECK(t->calls == t->budget && !active_local);
    observe(t, e->particles, e->progress, e->reset);
}

static void swarm(trial *t, ga_mt19937 *rng)
{
    particle particles[MAX_COUNT];
    search_state state = {0};
    selector choice = {0};
    monitor m = {0};
    local_context ctx = {0};
    int reset[MAX_COUNT] = {0};
    int blocks = t->ratio ? t->ratio : 4, next_local = blocks*t->block;
    double phase_start;
    int i, j;
    ctx.radius = 0.1;
    for (j = 0; j < t->dim; ++j) {
        state.step[j] = ctx.step[j] = 0.1;
        ctx.sign[j] = 1;
    }
    for (i = 0; i < t->count; ++i) {
        particle *p = &particles[i];
        memcpy(p->x, t->initial[i], t->dim * sizeof(double));
        for (j = 0; j < t->dim; ++j) p->v[j] = vmax*(2*uniform(rng) - 1);
        p->error = DBL_MAX;
        remember(p, evaluate(t, p->x), t->dim);
    }
    if (t->controls) observe(t, particles, &m, reset);
    if (t->joint) {
        exchange e = {particles, rng, reset, &m, t->best, NULL};
        joint_search(t, &e, &ctx);
    }
    phase_start = t->best;
    while (t->timed ? t->recorded < 3 : t->calls < t->budget) {
        if (t->local && (t->block ? t->calls == next_local && t->calls+t->block <= t->budget
                                  : (t->calls/t->count)%5 == 0)) {
            double middle = t->best;
            if (t->continuity) {
                exchange e = {particles, rng, reset, &m, middle, NULL};
                ctx.bridge = &e;
                do {
                    gaul_search(t, &ctx);
                } while (t->calls < t->budget);
                ctx.bridge = NULL;
                observe(t, particles, &m, reset);
                break;
            }
            refine(t, particles, &state, &ctx);
            if (t->switching) {
                printf("%c:%.17g:%.17g ", t->local == SIMPLEX_SEARCH ? 'S' : 'H',
                       middle, t->best);
                t->local = next_method(&choice, t->local, middle, t->best, t->learning);
            }
            if (t->adaptive) {
                printf("%d:%.17g:%.17g:%.17g ", blocks, phase_start, middle, t->best);
                blocks = swarm_blocks(phase_start, middle, t->best, blocks);
                phase_start = t->best;
            }
            /* A fixed share may end with a shorter proportional cycle. */
            if (t->ratio && t->calls < t->budget &&
                t->budget-t->calls < (blocks+1)*t->block)
                t->block = (t->budget-t->calls)/(blocks+1);
            next_local = t->calls + blocks*t->block;
            if (t->allocation && t->calls == t->budget) putchar(',');

            observe(t, particles, &m, reset);
            continue;
        }
        swarm_sweep(t, particles, rng, reset);
        if (t->allocation && t->calls == t->budget) putchar(',');
        if (t->controls) observe(t, particles, &m, reset);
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

static void hybrid_contract(void)
{
    trial t = {0};
    particle sample[20] = {0};
    search_state state = {0};
    selector choice = {0}, tie = {0};
    int i;
    CHECK(next_method(&choice, HILL_SEARCH, 1, 1, 1) == SIMPLEX_SEARCH);
    for (i = 1; i <= 4; ++i)
        CHECK(next_method(&choice, SIMPLEX_SEARCH, 2, 1, 1) ==
              (i == 4 ? HILL_SEARCH : SIMPLEX_SEARCH));
    CHECK(next_method(&tie, SIMPLEX_SEARCH, 0, 0, 1) == HILL_SEARCH);
    CHECK(next_method(&tie, HILL_SEARCH, 0, 0, 1) == SIMPLEX_SEARCH);
    CHECK(next_method(&tie, SIMPLEX_SEARCH, 1, 0, 0) == HILL_SEARCH);
    CHECK(swarm_blocks(1, 1, 0.1, 4) == 1);
    CHECK(swarm_blocks(1, 0.1, 0.1, 4) == 9);
    CHECK(swarm_blocks(0, 0, 0, 1) == 4);
    CHECK(swarm_blocks(1, 0.1, 0.05, 4) == 1);
    for (i = 0; i < 20; ++i) sample[i].error = 10;
    CHECK(guide_index(sample, RING_GUIDE, 0) == 0);
    sample[19].error = 2;
    sample[4].error = 3;
    CHECK(guide_index(sample, RING_GUIDE, 0) == 19);
    CHECK(guide_index(sample, GRID_GUIDE, 0) == 4);
    sample[15].error = 1;
    CHECK(guide_index(sample, GRID_GUIDE, 0) == 15);
    CHECK(guide_index(sample, RING_GUIDE, 5) == 4);
    CHECK(guide_index(sample, GRID_GUIDE, 5) == 5);
    t.trigger = SLOW_PROGRESS;
    t.best = 0.995;
    CHECK(signal_restart(&t, 1, 0.1) && !signal_restart(&t, 2, 0));
    t.trigger = NO_PROGRESS;
    CHECK(!signal_restart(&t, 1, 0) && signal_restart(&t, t.best, 0.1));
    t.best = target;
    CHECK(!signal_restart(&t, target, 0));
    t.dim = t.count = t.budget = 20;
    t.best = t.point[0] = 1;
    sample[15].v[0] = 2;
    for (i = 0; i < 20; ++i) state.step[i] = 0.5;
    refine(&t, sample, &state, NULL);
    CHECK(t.calls == 20 && t.probes == 20 && t.gains == 1 && state.axis == 10);
    CHECK(t.best == 0.25 && sample[15].error == t.best && sample[15].v[0] == 0);
    CHECK(sample[15].personal[0] == 0.5 && sample[15].x[0] == 0.5);
    CHECK(state.step[1] == 0.25 && state.step[0] > 0.5);
}

/* Compare every scored point with a single uninterrupted GAUL call. */
static void continuation_contract(void)
{
    enum { PROBES = 4000, STEP = 50 };
    trial t = {0};
    local_context ctx = {0};
    particle particles[20] = {0};
    monitor m = {0};
    int reset[20] = {0};
    ga_mt19937 *rng = ga_mt19937_create(60);
    exchange e = {particles, rng, reset, &m, 0, NULL};
    int i, j;
    t.dim = 40;
    t.count = 20;
    t.function = ROSENBROCK;
    t.policy = REFLECT;
    t.local = SIMPLEX_SEARCH;
    t.inertia = 0.7298;
    t.c1 = 2;
    t.c2 = 1;
    t.cap = limit;
    t.block = t.budget = PROBES;
    t.best = objective(&t, t.point);
    ctx.test_path = malloc(PROBES*t.dim*sizeof(double));
    CHECK(ctx.test_path && rng);
    ctx.radius = 0.1;
    random_seed(60);
    gaul_search(&t, &ctx);
    CHECK(t.probes == PROBES);

    t.calls = t.probes = t.hit = t.starts = 0;
    t.continuity = RESUME;
    t.block = STEP;
    t.budget = 5*PROBES - 4*STEP;
    memset(t.point, 0, sizeof(t.point));
    t.best = e.before = m.previous = objective(&t, t.point);
    for (i = 0; i < t.count; ++i) {
        particles[i].error = DBL_MAX;
        remember(&particles[i], t.best, t.dim);
        for (j = 0; j < t.dim; ++j) particles[i].v[j] = uniform(rng);
    }
    ctx.radius = 0.1;
    ctx.bridge = &e;
    random_seed(60);
    gaul_search(&t, &ctx);
    CHECK(t.starts == 1 && t.probes == PROBES && t.calls == t.budget);
    free(ctx.test_path);
    ga_mt19937_destroy(rng);
}

static void contract(void)
{
    trial t = {0};
    particle p = {0};
    double x = 4.5, v = 10;
    hybrid_contract();
    geometry_contract();
    {
        double optimum[MAX_DIM] = {0};
        int i;
        t.dim = 40;
        t.function = GRIEWANK;
        CHECK(objective(&t, optimum) == 0);
        for (i = 0; i < t.dim; ++i) optimum[i] = 4.20968746359982;
        t.function = SCHWEFEL;
        CHECK(objective(&t, optimum) < 1e-10);
        memset(&t, 0, sizeof(t));
    }
    continuation_contract();
    {
        particle sample[8] = {0};
        int reset[8] = {0};
        t.count = 8;
        t.dim = 1;
        CHECK(spread(&t, sample) == 0);
        sample[0].x[0] = 4;
        sample[1].x[0] = -4;
        CHECK(spread(&t, sample) == 0.2);
        CHECK(feedback(0) == 0.86 && fabs(feedback(0.2) - 0.62) < 1e-12);
        CHECK(fabs(feedback(0.05) - 0.74) < 1e-12);
        CHECK(stalled(1, 1, 0) && !stalled(1, 1, 0.001));
        CHECK(!stalled(1, 0.99, 0) && !stalled(target, target, 0));
        sample[7].error = 1;
        mark_worst(&t, sample, reset);
        CHECK(!reset[0] && reset[7] && reset[1] && !reset[2]);
    }
    t.inertia = 0.7298;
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

#include "race.h"

static int problem(trial *t, char **argv)
{
    int seed;
    {
        const char *names[] = {"sphere", "rosenbrock", "rastrigin", "ackley",
                               "ellipsoid", "shifted", "nearbox", "face"};
        while (t->function <= FACE && strcmp(names[t->function], argv[2])) ++t->function;
        CHECK(t->function <= FACE);
    }
    t->dim = atoi(argv[3]);
    seed = atoi(argv[4]);
    CHECK(t->dim >= 2 && t->dim <= MAX_DIM && seed >= 0 && seed <= 129);
    t->best = DBL_MAX;
    prepare(t);
    return seed;
}

static double api_score(const double *x, size_t dim, void *data)
{
    trial *t = data;
    CHECK(dim == (size_t)t->dim);
    return evaluate(t, x);
}

/* Reuse the study objectives and check the API incumbent independently
 * at each budget. No prototype movement code runs on this path. */
static void api_boundaries(trial *t, char **argv, int restart)
{
    const int marks[] = {BUDGET, 100000, LONG_BUDGET};
    int i, seed = problem(t, argv);
    ga_pso_options opt;
    ga_pso_result result;
    ga_pso_context *ctx;
    double lo[MAX_DIM], hi[MAX_DIM], point[MAX_DIM];
    CHECK(!strcmp(argv[5], "original") || !strcmp(argv[5], "selected"));
    CHECK(!strcmp(argv[6], "stop") || !strcmp(argv[6], "reflect"));
    CHECK(ga_pso_defaults(&opt, !strcmp(argv[5], "original") ?
                          GA_PSO_CLASSIC : GA_PSO_SELECTED) == GA_PSO_OK);
    opt.generator = GA_PSO_MT19937;
    opt.seed = seed;
    opt.boundary = !strcmp(argv[6], "stop") ? GA_PSO_CLAMP : GA_PSO_REFLECT;
    if (restart) {
        opt.restart = GA_PSO_PARTIAL;
        opt.use_target = 1;
        opt.target = target;
        t->controls = OBSERVE; /* Print the public counters below. */
    }
    t->count = (int)opt.particles;
    t->budget = LONG_BUDGET;
    for (i = 0; i < t->dim; ++i) {
        lo[i] = -limit;
        hi[i] = limit;
    }
    CHECK(ga_pso_create(&ctx, t->dim, lo, hi, api_score, t, &opt) == GA_PSO_OK);
    for (i = 0; i < 3; ++i) {
        ga_pso_status status = ga_pso_run(ctx, marks[i]-t->calls);
        int hit = restart ? t->hit : 0;
        CHECK(status == (hit ? GA_PSO_TARGET : GA_PSO_OK));
        CHECK(ga_pso_get_result(ctx, &result, point, t->dim) == GA_PSO_OK);
        CHECK(t->calls == (hit ? hit : marks[i]) && result.evaluations == (uint64_t)t->calls);
        CHECK(result.first_hit == (uint64_t)hit);
        CHECK(result.sweeps == (t->calls < t->count ? 0 : result.evaluations/opt.particles-1));
        if (restart) {
            int j;
            printf("%d,%.17g,%.17g,%d,%llu,%llu,", t->calls, t->start, result.best_value,
                   hit, (unsigned long long)result.restarts, (unsigned long long)result.replacements);
            for (j = 0; j < t->dim; ++j) printf("%s%.17g", j ? " " : "", point[j]);
            putchar('\n');
        }
        CHECK(result.best_value == t->best && !memcmp(point, t->point, t->dim*sizeof(double)));
    }
    ga_pso_destroy(ctx);
}

int main(int argc, char **argv)
{
    trial t = {0};
    ga_mt19937 *rng;
    geometry shape = {0};
    int i, j, seed, mode = 0;
    double start, elapsed;
    if (argc == 7 && (!strcmp(argv[1], "--api-boundaries") ||
                      !strcmp(argv[1], "--api-diversity"))) {
        api_boundaries(&t, argv, !strcmp(argv[1], "--api-diversity"));
        return 0;
    }
    if ((argc == 7 || argc == 8) && !strcmp(argv[1], "--restart")) {
        int policy = atoi(argv[6]);
        CHECK(policy >= BASELINE && policy <= JUMP);
        CHECK(argc != 8 || !strcmp(argv[7], "--time-only"));
        return run_race(argv[2], atoi(argv[3]), atoi(argv[4]), argv[5], argc == 8, policy);
    }
    if ((argc == 5 || argc == 6 || argc == 7) && !strcmp(argv[1], "--race")) {
        CHECK(argc != 7 || !strcmp(argv[6], "--time-only"));
        return run_race(argv[2], atoi(argv[3]), atoi(argv[4]),
                        argc >= 6 ? argv[5] : NULL, argc == 7, -1);
    }
    if (argc == 2 && !strcmp(argv[1], "--check")) {
        contract();
        race_contract();
        return 0;
    }
    t.count = COUNT;
    t.inertia = 0.7298;
    t.budget = BUDGET;
    t.c1 = t.c2 = 1.49618;
    t.cap = vmax;
    if ((argc >= 10 && argc <= 12) || (argc >= 15 && argc <= 20)) {
        t.timed = !strcmp(argv[5], "--time");
        if (argc >= 11) {
            const char *policies[] = {"stop", "keep", "reflect", "damp"};
            CHECK(!strcmp(argv[5], "--long"));
            while (t.policy <= DAMP && strcmp(argv[10], policies[t.policy])) ++t.policy;
            CHECK(t.policy <= DAMP && (!t.policy || !strcmp(argv[1], "pso")));
            t.budget = LONG_BUDGET;
            if (argc >= 12) {
                CHECK(!strcmp(argv[1], "pso"));
                t.controls = OBSERVE;
                if (!strcmp(argv[11], "adaptive")) t.controls |= ADAPT;
                else if (!strcmp(argv[11], "restart")) t.controls |= RESTART;
                else if (!strcmp(argv[11], "both")) t.controls |= ADAPT | RESTART;
                else CHECK(!strcmp(argv[11], "fixed"));
            }
        } else CHECK(t.timed || !strcmp(argv[5], "--fixed"));
        t.count = atoi(argv[6]);
        t.c1 = atof(argv[7]);
        t.c2 = atof(argv[8]);
        t.cap = atof(argv[9]);
        CHECK(t.count >= 6 && t.count <= MAX_COUNT && BUDGET % t.count == 0);
        CHECK(t.c1 > 0 && t.c1 <= 4 && t.c2 > 0 && t.c2 <= 4 && t.cap >= 0);
        if (argc >= 15) {
            CHECK(t.count == 20 && t.controls == (OBSERVE | RESTART) && t.policy == REFLECT);
            t.experiment = 1;
            if (!strcmp(argv[12], "ring")) t.topology = RING_GUIDE;
            else if (!strcmp(argv[12], "grid")) t.topology = GRID_GUIDE;
            else CHECK(!strcmp(argv[12], "global"));
            if (!strcmp(argv[13], "slow")) t.trigger = SLOW_PROGRESS;
            else if (!strcmp(argv[13], "flat")) t.trigger = NO_PROGRESS;
            else CHECK(!strcmp(argv[13], "collapse"));
            t.local = !strcmp(argv[14], "coordinate");
            if (argc >= 16) {
                CHECK(!t.topology && !t.trigger);
                if (!strcmp(argv[14], "simplex")) t.local = SIMPLEX_SEARCH;
                if (!strcmp(argv[14], "hill")) t.local = HILL_SEARCH;
                if (!strcmp(argv[14], "alternate-s") || !strcmp(argv[14], "alternate-h") ||
                    !strcmp(argv[14], "feedback-s") || !strcmp(argv[14], "feedback-h")) {
                    CHECK(argc == 16 || argc >= 18);
                    t.switching = 1;
                    t.learning = argv[14][0] == 'f';
                    t.local = argv[14][strlen(argv[14])-1] == 's' ? SIMPLEX_SEARCH : HILL_SEARCH;
                }
                t.block = atoi(argv[15]);
                if (argc >= 18) {
                    CHECK(t.switching && (t.block == 400 || t.block == 2000));
                    if (argc >= 19) {
                        CHECK(t.block == 2000 && !strcmp(argv[18], "--million"));
                        t.budget = 1000000;
                    }
                    t.allocation = 1;
                    t.adaptive = !strcmp(argv[16], "feedback");
                    CHECK(t.adaptive || !strcmp(argv[16], "fixed"));
                    t.joint = !strcmp(argv[17], "rebase") ? REBASE : FRESH;
                    CHECK(t.joint == REBASE || !strcmp(argv[17], "fresh"));
                    if (argc == 20) {
                        const char *names[] = {"", "isotropic", "diagonal", "direction",
                                               "full", "scheduled"};
                        CHECK(t.learning && t.adaptive && t.joint == REBASE);
                        for (mode = ISOTROPIC; mode <= SCHEDULED; ++mode)
                            if (!strcmp(argv[19], names[mode])) break;
                        CHECK(mode <= SCHEDULED);
                    }
                } else if (argc == 17) {
                    if (!strcmp(argv[16], "fresh")) t.continuity = FRESH;
                    if (!strcmp(argv[16], "resume")) t.continuity = RESUME;
                    if (!strcmp(argv[16], "rebase")) t.continuity = REBASE;
                    t.allocation = !t.continuity;
                    t.adaptive = !strcmp(argv[16], "feedback");
                    if (!strcmp(argv[16], "ten")) t.ratio = 9;
                    if (!strcmp(argv[16], "half")) t.ratio = 1;
                    CHECK(t.continuity || t.adaptive || t.ratio || !strcmp(argv[16], "fixed"));
                    if (t.continuity) CHECK(t.local == SIMPLEX_SEARCH &&
                        (t.block == 50 || t.block == 100 || t.block == 200 || t.block == 400));
                    else if (!strcmp(argv[14], "none")) CHECK(!t.block && !t.adaptive && !t.ratio);
                    else CHECK(t.local == SIMPLEX_SEARCH &&
                               (t.block == 400 || t.block == 1000 || t.block == 2000 ||
                                t.block == 4000 || t.block == 8000 || t.block == 20000));
                } else CHECK(t.local && (t.block == 400 || t.block == 2000));
            } else CHECK(t.local || !strcmp(argv[14], "none"));
        }
        if (t.controls) CHECK(t.count == 20 || t.count == 40);
        if (t.budget >= LONG_BUDGET) CHECK(t.cap > 0 && t.cap <= limit);
        if (!t.cap) t.cap = DBL_MAX;
    } else CHECK(argc == 5);
    t.best_de = !strcmp(argv[1], "best");
    CHECK(t.best_de || !strcmp(argv[1], "de") || !strcmp(argv[1], "pso"));
    seed = problem(&t, argv);
    if (mode) {
        geometry_init(&shape, t.dim, mode, seed);
        t.shape = &shape;
    }
    start = t.clock_start = seconds();
    if (t.local == SIMPLEX_SEARCH || t.switching) random_seed(seed);
    rng = ga_mt19937_create(seed);
    CHECK(rng);
    for (i = 0; i < t.count; ++i)
        for (j = 0; j < t.dim; ++j)
            t.initial[i][j] = limit*(2*uniform(rng) - 1);
    if (!strcmp(argv[1], "pso")) swarm(&t, rng);
    else differential(&t, seed);
    if (t.shape) ga_mt19937_destroy(shape.rng);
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
    if (t.budget >= LONG_BUDGET) return 0;
    printf("%.17g,%.17g,%.17g,%.17g,%d,%d,%.3f,%ld,",
           t.start, t.at2000, t.at10000, t.best, t.hit, t.calls, elapsed*1e6, peak_kib());
    for (j = 0; j < t.dim; ++j) printf("%s%.17g", j ? " " : "", t.point[j]);
    putchar('\n');
    return 0;
}
