/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GAUL_TSP_STUDY_H
#define GAUL_TSP_STUDY_H
#include <gaul.h>

enum { LIMIT = 100, POP = 32, TRIAL = 2048 };
typedef int graph[LIMIT][LIMIT];
typedef struct { int path[LIMIT], cost; } tour;
enum { TSP_DEADLINES = 3 };
typedef struct {
    tour best;
    int valid, evaluations, probes, moves;
    double last;
} snapshot;
typedef struct {
    double start, last;
    int count;
    snapshot points[TSP_DEADLINES];
} timeline;

typedef struct {
    ga_mt19937 *local;
    int probes, moves;
    timeline *timing;
    tour best;
    int valid, evaluations, first_best, at128, at512;
} result;

int draw(ga_mt19937 *rng, int bound);
int nearest(graph g, int n, ga_mt19937 *rng, int u, const int *seen);
double assess(graph g, int n, int *path, result *r);
enum crossover { OX, PMX, CX, ERX };
void genetic(graph g, int n, uint32_t seed, int greedy, enum crossover op,
             result *r, timeline *timing, ga_mt19937 *local);
void permutation_checks(void);
#endif
