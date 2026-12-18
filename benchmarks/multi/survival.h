/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_SURVIVAL_H
#define BENCHMARK_SURVIVAL_H

enum { POOL_LIMIT = 2000 };
typedef enum { NATIVE, MAXIMIN, FRONTS, NSGA2, HYBRID, HYBRID_RANK } policy;
typedef struct {
  double x, y, crowding;
  int rank, keep;
} candidate;

/* Input order breaks ties and supplies scalar fill for MAXIMIN. */
int bounded_select(candidate *pool, int size, int target, policy mode);
int interval_select(candidate *pool, int size, int target, policy mode);
int crowded_better(const candidate *a, const candidate *b);
#endif
