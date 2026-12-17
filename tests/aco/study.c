/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Sequential, symmetric travelling salesman experiment. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { N = 10, ANTS = 8, BUDGET = 128, OPTIMUM = 121 };
typedef int graph[N][N];
typedef double trails[N][N];
typedef struct { int path[N], cost; } tour;
typedef struct { tour best; int valid, evaluations, first_best; } result;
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

static int draw(ga_mt19937 *rng, int n)
{
    uint32_t v;
    CHECK(n > 0 && ga_mt19937_bounded(rng, (uint32_t)n, &v));
    return (int)v;
}

static int valid_graph(graph g)
{
    int i, j;
    for (i = 0; i < N; ++i) {
        if (g[i][i] != 0) return 0;
        for (j = 0; j < i; ++j)
            if (g[i][j] < -1 || g[i][j] > 1000000 || g[i][j] != g[j][i])
                return 0;
    }
    return 1;
}

/* Every attempt is evaluated exactly once, including incomplete tours. */
static int evaluate(graph g, const tour *t)
{
    int i, seen[N] = {0}, cost = 0;
    for (i = 0; i < N; ++i) {
        int u = t->path[i], v = t->path[(i + 1) % N];
        if (u < 0 || u >= N || seen[u] || v < 0 || v >= N || g[u][v] < 0)
            return -1;
        seen[u] = 1;
        cost += g[u][v];
    }
    return cost;
}

static int choose(graph g, trails tau, enum method method, ga_mt19937 *rng,
                  int u, const int *seen)
{
    int v, count = 0, nearest = -1, choices[N];
    double total = 0, cumulative[N], x;
    for (v = 0; v < N; ++v) {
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

static void update(trails tau, double rho, const tour *batch, int count)
{
    int i, j;
    for (i = 0; i < N; ++i)
        for (j = 0; j < N; ++j) {
            tau[i][j] *= 1.0 - rho;
            if (tau[i][j] < 1e-6) tau[i][j] = 1e-6;
        }
    for (i = 0; i < count; ++i) {
        if (batch[i].cost < 0) continue;
        for (j = 0; j < N; ++j) {
            int u = batch[i].path[j], v = batch[i].path[(j + 1) % N];
            tau[u][v] += 10.0 / (1.0 + batch[i].cost);
            tau[v][u] = tau[u][v];
        }
    }
}

static int search(graph g, enum method method, uint32_t seed, int budget,
                  int ants, double rho, result *out)
{
    int i, j;
    ga_mt19937 *rng;
    trails tau;
    tour batch[ANTS];
    if (!valid_graph(g) || budget <= 0 || ants < 1 || ants > ANTS ||
        !(rho >= 0 && rho <= 1)) return 0;
    rng = ga_mt19937_create(seed);
    CHECK(rng);
    memset(out, 0, sizeof *out);
    out->best.cost = -1;
    for (i = 0; i < N; ++i)
        for (j = 0; j < N; ++j) tau[i][j] = 1;
    while (out->evaluations < budget) {
        int count = budget - out->evaluations;
        if (count > ants) count = ants;
        for (i = 0; i < count; ++i) {
            int seen[N] = {0};
            tour *t = &batch[i];
            t->path[0] = draw(rng, N);
            for (j = 1; j < N; ++j) {
                int u = t->path[j - 1];
                seen[u] = 1;
                t->path[j] = choose(g, tau, method, rng, u, seen);
                if (t->path[j] < 0) break;
            }
            t->cost = evaluate(g, t);
            ++out->evaluations;
            if (t->cost < 0) continue;
            ++out->valid;
            if (out->best.cost < 0 || t->cost < out->best.cost) {
                out->best = *t;
                out->first_best = out->evaluations;
            }
        }
        if (method == ANT) update(tau, rho, batch, count);
    }
    ga_mt19937_destroy(rng);
    return 1;
}

static void contract(void)
{
    graph g = {{0}};
    result r;
    int i, method;
    tour t = {{0,1,2,3,4,5,6,7,8,9}, 0};
    trails tau = {{0}};
    int seen[N] = {1};
    ga_mt19937 *rng = ga_mt19937_create(0);
    CHECK(rng);
    /* With unit weights the first uniform draw is 0.5488... */
    for (i = 1; i < N; ++i) tau[0][i] = 1;
    CHECK(choose(g, tau, ANT, rng, 0, seen) == 5);
    CHECK(ga_mt19937_seed(rng, 0));
    tau[0][1] = 100;
    CHECK(choose(g, tau, ANT, rng, 0, seen) == 1);
    ga_mt19937_destroy(rng);
    CHECK(evaluate(g, &t) == 0);
    tau[0][1] = tau[1][0] = 2;
    update(tau, 0.25, &t, 1);
    CHECK(tau[1][0] == 11.5 && tau[0][1] == 11.5 && tau[9][0] > 10);
    t.cost = -1;
    update(tau, 1, &t, 1);
    CHECK(tau[1][0] == 1e-6);
    t.path[9] = 0;
    CHECK(evaluate(g, &t) < 0);
    t.path[9] = 9;
    CHECK(!search(g, ANT, 0, 0, 1, 0, &r));
    CHECK(!search(g, ANT, 0, 1, 0, 0, &r));
    CHECK(!search(g, ANT, 0, 1, ANTS + 1, 0, &r));
    CHECK(!search(g, ANT, 0, 1, 1, -0.1, &r));
    CHECK(!search(g, ANT, 0, 1, 1, 1.1, &r));
    CHECK(search(g, ANT, UINT32_MAX, 1, 1, 0, &r) && r.best.cost == 0);
    CHECK(search(g, ANT, 0, 13, ANTS, 1, &r) && r.valid == 13 && r.evaluations == 13);
    g[9][0] = -1;
    CHECK(!valid_graph(g));
    g[0][9] = -1;
    CHECK(evaluate(g, &t) < 0);
    for (i = 0; i < N; ++i)
        if (i != 4) g[4][i] = g[i][4] = -1;
    for (method = ANT; method <= GREEDY; ++method) {
        CHECK(search(g, (enum method)method, 0, 13, ANTS, 0.25, &r));
        CHECK(r.evaluations == 13 && !r.valid && r.best.cost == -1);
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
    CHECK(argc == 1);
    for (i = 0; i < N; ++i)
        for (j = 0; j < N; ++j) CHECK(scanf("%d", &g[i][j]) == 1);
    puts("seed,method,cost,gap,valid,evaluations,first_best,elapsed_us,tour");
    for (seed = 0; seed < 30; ++seed) {
        for (k = 0; k < 2; ++k) {
            enum method m = (seed + k) % 2 ? GREEDY : ANT;
            result r;
            double start = seconds(), elapsed;
            CHECK(search(g, m, seed, BUDGET, ANTS, 0.25, &r));
            elapsed = seconds() - start;
            CHECK(r.valid && r.best.cost == evaluate(g, &r.best));
            printf("%d,%s,%d,%d,%d,%d,%d,%.3f,", seed, m == ANT ? "aco" : "greedy",
                   r.best.cost, r.best.cost - OPTIMUM, r.valid, r.evaluations,
                   r.first_best, elapsed * 1e6);
            for (i = 0; i < N; ++i) printf("%d", r.best.path[i]);
            putchar('\n');
        }
    }
    return 0;
}
