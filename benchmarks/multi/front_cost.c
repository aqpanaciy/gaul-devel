/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Controlled front sizes, independent of evolution and fitness costs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../continuous/rotation.h"
#include "survival.h"

typedef int (*selector)(candidate *, int, int, policy);
static candidate scan[POOL_LIMIT], heap[POOL_LIMIT];

static void fixture(int n, int front, int gaps)
{
  unsigned state = 185303;
  int i;
  for (i = 0; i < n; ++i) {
    double x = i/(double)(front-1);
    if (gaps) x = 0.5*x + 0.125*((5*i)/front);
    scan[i].x = i < front ? x : 2 + x;
    scan[i].y = i < front ? 1 - sqrt(x) : 2 + (n-i)/(double)n;
  }
  /* Repeat the same permutation for all shapes and lengths of the front. */
  for (i = n-1; i > 0; --i) {
    candidate tmp = scan[i];
    int j;
    state = state*1664525u+1013904223u;
    j = (int)(state%(unsigned)(i+1));
    scan[i] = scan[j];
    scan[j] = tmp;
  }
  for (i = 0; i < n; ++i) heap[i] = scan[i];
}

static double sample(selector choose, candidate *pool, int n, int target, int loops)
{
  double start = monotonic_seconds();
  int i;
  for (i = 0; i < loops; ++i)
    if (!choose(pool, n, target, MAXIMIN)) exit(EXIT_FAILURE);
  return (monotonic_seconds()-start)/loops;
}

static void compare(int n, int target, int front, int gaps)
{
  int i, repeat, kept = 0, first = 0;
  int loops = 4000/n;
  fixture(n, front, gaps);
  sample(bounded_select, scan, n, target, 1);
  sample(interval_select, heap, n, target, 1);
  for (i = 0; i < n; ++i) {
    if (scan[i].keep != heap[i].keep || scan[i].rank != heap[i].rank) exit(EXIT_FAILURE);
    kept += heap[i].keep;
    first += heap[i].rank == 0;
  }
  if (kept != target || first != front) exit(EXIT_FAILURE);
  for (repeat = 0; repeat < 8; ++repeat) {
    double a, b;
    if (repeat%2) {
      b = sample(interval_select, heap, n, target, loops);
      a = sample(bounded_select, scan, n, target, loops);
    } else {
      a = sample(bounded_select, scan, n, target, loops);
      b = sample(interval_select, heap, n, target, loops);
    }
    printf("%d,%d,%d,%s,%d,%d,%.17g,%.17g\n", n, target, front,
           gaps ? "gapped" : "smooth", repeat, loops, a, b);
  }
}

int main(void)
{
  const int targets[] = {100, 250, 500, 1000};
  int shape, i, j;
  puts("pool,target,front,shape,repeat,loops,scan_s,heap_s");
  for (shape = 0; shape < 2; ++shape) {
    for (i = 0; i < 4; ++i) {
      int n = targets[i];
      int sizes[] = {n/2, n, n+1, 11*n/10, 5*n/4, 3*n/2, 7*n/4, 2*n};
      for (j = 0; j < 8; ++j) compare(2*n, n, sizes[j], shape);
    }
    /* Hold both the pool and number of survivors fixed. */
    for (i = 0; i < 4; ++i) {
      compare(2000, 100, targets[i], shape);
      compare(2000, 100, 2*targets[i]-1, shape);
    }
    compare(2000, 100, 2000, shape);
  }
  return fflush(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
