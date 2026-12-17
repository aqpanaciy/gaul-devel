/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GAUL_TSP_STUDY_H
#define GAUL_TSP_STUDY_H
#include <gaul.h>

enum { LIMIT = 64, POP = 32, TRIAL = 2048 };
typedef int graph[LIMIT][LIMIT];
typedef struct { int path[LIMIT], cost; } tour;
typedef struct {
    tour best;
    int valid, evaluations, first_best, at128, at512;
} result;

int draw(ga_mt19937 *rng, int bound);
int nearest(graph g, int n, ga_mt19937 *rng, int u, const int *seen);
double assess(graph g, int n, const int *path, result *r);
void genetic(graph g, int n, uint32_t seed, int greedy, result *r);
void permutation_checks(void);
#endif
