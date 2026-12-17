/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Sequential, symmetric travelling salesman experiment. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "tsp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { N = 10, ANTS = 8, BUDGET = 128, OPTIMUM = 121 };
typedef double trails[LIMIT][LIMIT];
enum method { ANT, GREEDY };

static void check(int ok, int line)
{
    if (!ok) {
        fprintf(stderr, "ACO check failed at line %d\n", line);
        exit(EXIT_FAILURE);
    }
}
#define CHECK(x) check(!!(x), __LINE__)

static double seconds(void)
{
#ifdef _WIN32
    LARGE_INTEGER t, hz;
    CHECK(QueryPerformanceFrequency(&hz) && QueryPerformanceCounter(&t));
    return (double)t.QuadPart / hz.QuadPart;
#else
    struct timespec t;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &t) == 0);
    return t.tv_sec + 1e-9 * t.tv_nsec;
#endif
}

int draw(ga_mt19937 *rng, int n)
{
    uint32_t v;
    CHECK(n > 0 && ga_mt19937_bounded(rng, (uint32_t)n, &v));
    return (int)v;
}

static int valid_graph(graph g, int n)
{
    int i, j;
    for (i = 0; i < n; ++i) {
        if (g[i][i] != 0) return 0;
        for (j = 0; j < i; ++j)
            if (g[i][j] < -1 || g[i][j] > 1000000 || g[i][j] != g[j][i])
                return 0;
    }
    return 1;
}

static const int budgets_ms[TSP_DEADLINES] = {1, 5, 20};

/* Snapshot the prefix before accepting the next completed evaluation.
 * A preemption can cross several deadlines at once. */
static int accept_at(result *r, double elapsed)
{
    timeline *t = r->timing;
    while (t->count < TSP_DEADLINES && elapsed > budgets_ms[t->count] * 0.001) {
        snapshot *s = &t->points[t->count++];
        s->best = r->best;
        s->valid = r->valid;
        s->evaluations = r->evaluations;
        s->last = t->last;
        s->probes = r->probes;
        s->moves = r->moves;
    }
    if (t->count == TSP_DEADLINES) return 0;
    t->last = elapsed;
    return 1;
}

static int accept_attempt(result *r)
{
    return !r->timing || accept_at(r, seconds() - r->timing->start);
}

/* Non-adjacent edges i and j, including the closing edge. Symmetry
 * leaves all internal edge costs unchanged when reversing the segment. */
static int exchange(graph g, int n, int *path, int i, int j)
{
    int a = path[i], b = path[i+1], c = path[j], d = path[(j+1) % n];
    int gain;
    if (g[a][c] < 0 || g[b][d] < 0) return 0;
    gain = g[a][b] + g[c][d] - g[a][c] - g[b][d];
    if (gain <= 0) return 0;
    for (++i; i < j; ++i, --j) {
        int tmp = path[i];
        path[i] = path[j];
        path[j] = tmp;
    }
    return gain;
}

enum { LOCAL_TOURS = 512, PROBES = 32 };

/* Only feasible tours can set records. Missing edges have a separate
 * penalty for ranking infeasible permutations in the GA. */
double assess(graph g, int n, int *path, result *r)
{
    int i, seen[LIMIT] = {0}, missing = 0, cost = 0, moves = 0;
    for (i = 0; i < n; ++i) {
        int u = path[i], v = path[(i + 1) % n];
        CHECK(u >= 0 && u < n && !seen[u] && v >= 0 && v < n);
        seen[u] = 1;
        if (g[u][v] < 0) ++missing;
        else cost += g[u][v];
    }
    if (r->local && !missing && r->valid < LOCAL_TOURS) {
        int k;
        CHECK(n >= 4);
        for (k = 0; k < PROBES; ++k) {
            int u = draw(r->local, n);
            int v = (u + 2 + draw(r->local, n-3)) % n;
            int gain = exchange(g, n, path, u < v ? u : v, u < v ? v : u);
            cost -= gain;
            moves += gain > 0;
        }
    }
    if (!accept_attempt(r)) return cost + missing * (1000000.0 * n + 1);
    ++r->evaluations;
    if (!missing) {
        if (r->local && r->valid < LOCAL_TOURS) {
            r->probes += PROBES;
            r->moves += moves;
        }
        ++r->valid;
        if (r->best.cost < 0 || cost < r->best.cost) {
            r->best.cost = cost;
            memcpy(r->best.path, path, n * sizeof(int));
            r->first_best = r->evaluations;
        }
    }
    if (r->evaluations == 128) r->at128 = r->best.cost;
    if (r->evaluations == 512) r->at512 = r->best.cost;
    return cost + missing * (1000000.0 * n + 1);
}

static int choose(graph g, int n, trails tau, enum method method, ga_mt19937 *rng,
                  int u, const int *seen)
{
    int v, count = 0, nearest = -1, choices[LIMIT];
    double total = 0, cumulative[LIMIT], x;
    for (v = 0; v < n; ++v) {
        double d;
        if (seen[v] || g[u][v] < 0) continue;
        choices[count] = v;
        if (method == ANT) {
            d = 1.0 + g[u][v];
            total += tau[u][v] / (d * d);
            cumulative[count] = total;
        } else if (nearest < 0 || g[u][v] < g[u][nearest]) {
            nearest = v;
        }
        ++count;
    }
    if (!count) return -1;
    if (method == GREEDY)
        return draw(rng, 5) ? nearest : choices[draw(rng, count)];
    CHECK(ga_mt19937_uniform(rng, &x));
    x *= total;
    for (v = 0; v < count - 1; ++v)
        if (x < cumulative[v]) break;
    return choices[v];
}

int nearest(graph g, int n, ga_mt19937 *rng, int u, const int *seen)
{
    return choose(g, n, NULL, GREEDY, rng, u, seen);
}

static void update(trails tau, int n, double rho, const tour *batch, int count)
{
    int i, j;
    for (i = 0; i < n; ++i)
        for (j = 0; j < n; ++j) {
            tau[i][j] *= 1.0 - rho;
            if (tau[i][j] < 1e-6) tau[i][j] = 1e-6;
        }
    for (i = 0; i < count; ++i) {
        if (batch[i].cost < 0) continue;
        for (j = 0; j < n; ++j) {
            int u = batch[i].path[j], v = batch[i].path[(j + 1) % n];
            tau[u][v] += 10.0 / (1.0 + batch[i].cost);
            tau[v][u] = tau[u][v];
        }
    }
}

static int run_search(graph g, int n, enum method method, uint32_t seed, int budget,
                  int ants, double rho, result *out, timeline *timing, ga_mt19937 *local)
{
    int i, j;
    ga_mt19937 *rng;
    trails tau;
    tour batch[ANTS];
    if (!valid_graph(g, n) || budget <= 0 || ants < 1 || ants > ANTS ||
        !(rho >= 0 && rho <= 1)) return 0;
    rng = ga_mt19937_create(seed);
    CHECK(rng);
    memset(out, 0, sizeof *out);
    out->best.cost = -1;
    out->timing = timing;
    out->local = local;
    for (i = 0; i < n; ++i)
        for (j = 0; j < n; ++j) tau[i][j] = 1;
    while (out->evaluations < budget) {
        int count = budget - out->evaluations;
        if (count > ants) count = ants;
        for (i = 0; i < count; ++i) {
            int seen[LIMIT] = {0};
            tour *t = &batch[i];
            t->path[0] = draw(rng, n);
            for (j = 1; j < n; ++j) {
                int u = t->path[j - 1];
                seen[u] = 1;
                t->path[j] = choose(g, n, tau, method, rng, u, seen);
                if (t->path[j] < 0) break;
            }
            if (j < n) {
                /* A dead end consumes one attempt without a closing tour. */
                t->cost = -1;
                if (!accept_attempt(out)) break;
                ++out->evaluations;
                if (out->evaluations == 128) out->at128 = out->best.cost;
                if (out->evaluations == 512) out->at512 = out->best.cost;
            } else {
                double cost = assess(g, n, t->path, out);
                if (timing && timing->count == TSP_DEADLINES) break;
                t->cost = cost > 1000000.0 * n ? -1 : (int)cost;
            }
        }
        if (timing && timing->count == TSP_DEADLINES) break;
        if (method == ANT) update(tau, n, rho, batch, count);
    }
    ga_mt19937_destroy(rng);
    return 1;
}

static int search(graph g, int n, enum method method, uint32_t seed, int budget,
                  int ants, double rho, result *out)
{
    return run_search(g, n, method, seed, budget, ants, rho, out, NULL, NULL);
}

static void check_deadlines(void)
{
    timeline t = {0};
    result r = {0};
    r.timing = &t;
    r.best.cost = -1;
    CHECK(accept_at(&r, 0.001));
    r.best.cost = 42;
    r.valid = r.evaluations = 1;
    CHECK(accept_at(&r, 0.006));
    CHECK(t.count == 2 && t.points[0].best.cost == 42 && t.points[1].evaluations == 1);
    r.best.cost = 35;
    CHECK(!accept_at(&r, 0.021));
    CHECK(t.points[2].best.cost == 35 && t.points[2].last == 0.006);
    CHECK(!accept_at(&r, 0.022) && t.count == TSP_DEADLINES);
}

static void check_exchanges(void)
{
    graph g = {{0}};
    result r = {0};
    int a[LIMIT], b[LIMIT], i, j, k, n;
    for (n = 4; n <= LIMIT; ++n) {
        int cost = 0;
        for (i = 0; i < n; ++i) {
            a[i] = i;
            for (j = 0; j < i; ++j)
                g[i][j] = g[j][i] = (7*i + 13*j) % 31;
        }
        for (i = 0; i < n; ++i) cost += g[i][(i+1) % n];
        for (i = 0; i < n-2; ++i) {
            for (j = i+2; j < n; ++j) {
                int candidate = 0, prev = 0, gain;
                if (!i && j == n-1) continue;
                /* Score the proposed cycle from scratch, including its return. */
                for (k = 1; k <= n; ++k) {
                    int next = k > i && k <= j ? i+1+j-k : k % n;
                    candidate += g[prev][next];
                    prev = next;
                }
                memcpy(b, a, n * sizeof(int));
                gain = exchange(g, n, b, i, j);
                CHECK(gain == (candidate < cost ? cost - candidate : 0));
                for (k = 0; k < n; ++k)
                    CHECK(b[k] == (gain && k > i && k <= j ? i+1+j-k : k));
            }
        }
    }
    g[0][2] = g[2][0] = -1;
    g[0][1] = g[1][0] = 1000000;
    CHECK(!exchange(g, 4, a, 0, 2) && a[1] == 1);
    r.local = ga_mt19937_create(7);
    CHECK(r.local);
    g[0][1] = g[1][0] = -1;
    CHECK(assess(g, 4, a, &r) > 4000000 && !r.probes && !r.valid);
    g[0][1] = g[1][0] = 1;
    for (i = 0; i <= LOCAL_TOURS; ++i) assess(g, 4, a, &r);
    CHECK(r.probes == LOCAL_TOURS * PROBES && !r.moves);
    ga_mt19937_destroy(r.local);
}

static void contract(void)
{
    graph g = {{0}};
    result r = {0};
    int i, method;
    tour t = {{0,1,2,3,4,5,6,7,8,9}, 0};
    trails tau = {{0}};
    int seen[N] = {1};
    ga_mt19937 *rng = ga_mt19937_create(0);
    CHECK(rng);
    /* With unit weights the first uniform draw is 0.5488... */
    for (i = 1; i < N; ++i) tau[0][i] = 1;
    CHECK(choose(g, N, tau, ANT, rng, 0, seen) == 5);
    CHECK(ga_mt19937_seed(rng, 0));
    tau[0][1] = 100;
    CHECK(choose(g, N, tau, ANT, rng, 0, seen) == 1);
    ga_mt19937_destroy(rng);
    CHECK(assess(g, N, t.path, &r) == 0);
    tau[0][1] = tau[1][0] = 2;
    update(tau, N, 0.25, &t, 1);
    CHECK(tau[1][0] == 11.5 && tau[0][1] == 11.5 && tau[9][0] > 10);
    t.cost = -1;
    update(tau, N, 1, &t, 1);
    CHECK(tau[1][0] == 1e-6);
    permutation_checks();
    check_exchanges();
    check_deadlines();
    CHECK(!search(g, N, ANT, 0, 0, 1, 0, &r));
    CHECK(!search(g, N, ANT, 0, 1, 0, 0, &r));
    CHECK(!search(g, N, ANT, 0, 1, ANTS + 1, 0, &r));
    CHECK(!search(g, N, ANT, 0, 1, 1, -0.1, &r));
    CHECK(!search(g, N, ANT, 0, 1, 1, 1.1, &r));
    CHECK(search(g, N, ANT, UINT32_MAX, 1, 1, 0, &r) && r.best.cost == 0);
    CHECK(search(g, N, ANT, 0, 13, ANTS, 1, &r) && r.valid == 13 && r.evaluations == 13);
    g[9][0] = -1;
    CHECK(!valid_graph(g, N));
    g[0][9] = -1;
    CHECK(assess(g, N, t.path, &r) > 1000000.0 * N && r.valid == 13);
    for (i = 0; i < N; ++i)
        if (i != 4) g[4][i] = g[i][4] = -1;
    for (method = ANT; method <= GREEDY; ++method) {
        CHECK(search(g, N, (enum method)method, 0, 13, ANTS, 0.25, &r));
        CHECK(r.evaluations == 13 && !r.valid && r.best.cost == -1);
    }
}

enum study { ORIGINAL, CROSSOVERS, LOCAL };

static void compare(int timed, enum study mode)
{
    const char *names[] = {"aco", "greedy", "ga", "ga_greedy", "pmx", "pmx_greedy",
                           "cx", "cx_greedy", "erx", "erx_greedy"};
    const char *hybrids[] = {"aco", "aco_2opt", "ga_greedy", "ga_greedy_2opt",
                             "erx_greedy", "erx_greedy_2opt"};
    const int base[] = {0, 3, 9};
    int methods = mode == LOCAL ? 6 : mode == CROSSOVERS ? 10 : 4;
    graph g;
    int n, seeds, seed, i, j, k, repeat = 0;
    CHECK(scanf("%d%d", &n, &seeds) == 2 && n >= 3 && n <= LIMIT && seeds > 0 && seeds <= 30);
    for (i = 0; i < n; ++i)
        for (j = 0; j < n; ++j) CHECK(scanf("%d", &g[i][j]) == 1);
    CHECK(valid_graph(g, n));
    if (mode == LOCAL) CHECK(n >= 4);
    if (timed) {
        CHECK(scanf("%d", &repeat) == 1 && repeat >= 0 && repeat < 3);
        printf("seed,method,ms,cost,valid,evaluations,last_us,elapsed_us,");
    } else printf("seed,method,at128,at512,cost,valid,evaluations,first_best,elapsed_us,");
    puts(mode == LOCAL ? "probes,moves,tour" : "tour");
    for (seed = timed ? -1 : 0; seed < seeds; ++seed) {
        for (k = 0; k < methods; ++k) {
            int slot = (seed + k + repeat + methods) % methods;
            int m = mode == LOCAL ? base[slot / 2] : slot;
            const char *name = mode == LOCAL ? hybrids[slot] : names[m];
            unsigned int stream = seed < 0 ? 30 : (unsigned int)seed;
            result r;
            timeline t = {0};
            ga_mt19937 *local = NULL;
            double start = seconds(), elapsed;
            t.start = start;
            if (mode == LOCAL && slot % 2) {
                local = ga_mt19937_create(stream ^ 0x80000000u);
                CHECK(local);
            }
            if (m < 2)
                CHECK(run_search(g, n, (enum method)m, stream, timed ? 100000000 : TRIAL,
                                 ANTS, 0.25, &r, timed ? &t : NULL, local));
            else
                genetic(g, n, stream, m % 2, (enum crossover)((m - 2) / 2), &r,
                        timed ? &t : NULL, local);
            if (local) ga_mt19937_destroy(local);
            elapsed = seconds() - start;
            if (timed) {
                CHECK(t.count == TSP_DEADLINES);
                if (seed < 0) continue;
                for (j = 0; j < TSP_DEADLINES; ++j) {
                    const snapshot *s = &t.points[j];
                    printf("%d,%s,%d,%d,%d,%d,%.3f,%.3f,", seed, name, budgets_ms[j],
                           s->best.cost, s->valid, s->evaluations, s->last * 1e6, elapsed * 1e6);
                    if (mode == LOCAL) printf("%d,%d,", s->probes, s->moves);
                    if (s->valid)
                        for (i = 0; i < n; ++i) printf("%s%d", i ? " " : "", s->best.path[i]);
                    putchar('\n');
                }
                continue;
            }
            CHECK(r.evaluations == TRIAL);
            printf("%d,%s,%d,%d,%d,%d,%d,%d,%.3f,", seed, name, r.at128, r.at512,
                   r.best.cost, r.valid, r.evaluations, r.first_best, elapsed * 1e6);
            if (mode == LOCAL) printf("%d,%d,", r.probes, r.moves);
            if (r.valid)
                for (i = 0; i < n; ++i) printf("%s%d", i ? " " : "", r.best.path[i]);
            putchar('\n');
        }
    }
}

int main(int argc, char **argv)
{
    graph g;
    int i, j, seed, k;
    if (argc == 2 && !strcmp(argv[1], "--check")) {
        contract();
        return 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "--compare") || !strcmp(argv[1], "--timed"))) {
        compare(!strcmp(argv[1], "--timed"), ORIGINAL);
        return 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "--cross") || !strcmp(argv[1], "--cross-time"))) {
        compare(!strcmp(argv[1], "--cross-time"), CROSSOVERS);
        return 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "--local") || !strcmp(argv[1], "--local-time"))) {
        compare(!strcmp(argv[1], "--local-time"), LOCAL);
        return 0;
    }
    CHECK(argc == 1);
    for (i = 0; i < N; ++i)
        for (j = 0; j < N; ++j) CHECK(scanf("%d", &g[i][j]) == 1);
    puts("seed,method,cost,gap,valid,evaluations,first_best,elapsed_us,tour");
    for (seed = 0; seed < 30; ++seed) {
        for (k = 0; k < 2; ++k) {
            enum method m = (seed + k) % 2 ? GREEDY : ANT;
            result r;
            double start = seconds(), elapsed;
            CHECK(search(g, N, m, seed, BUDGET, ANTS, 0.25, &r));
            elapsed = seconds() - start;
            CHECK(r.valid);
            printf("%d,%s,%d,%d,%d,%d,%d,%.3f,", seed, m == ANT ? "aco" : "greedy",
                   r.best.cost, r.best.cost - OPTIMUM, r.valid, r.evaluations,
                   r.first_best, elapsed * 1e6);
            for (i = 0; i < N; ++i) printf("%d", r.best.path[i]);
            putchar('\n');
        }
    }
    return 0;
}
