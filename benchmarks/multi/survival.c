/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <math.h>
#include <stdlib.h>
#include "survival.h"

static int compare_point(const void *pa, const void *pb)
{
  const candidate *a = *(candidate *const *)pa, *b = *(candidate *const *)pb;
  if (a->x != b->x) return a->x < b->x ? -1 : 1;
  if (a->y != b->y) return a->y < b->y ? -1 : 1;
  return (a > b) - (a < b);
}

int crowded_better(const candidate *a, const candidate *b)
{
  return a->rank == b->rank ? a->crowding > b->crowding : a->rank < b->rank;
}

static int compare_crowding(const void *pa, const void *pb)
{
  const candidate *a = *(candidate *const *)pa, *b = *(candidate *const *)pb;
  if (crowded_better(a, b)) return -1;
  if (crowded_better(b, a)) return 1;
  return (a > b) - (a < b);
}

/* In lexicographic order each front ends at its smallest y so far.
 * The first front with tail > y accepts the next point. Equal objective
 * pairs share a rank even though the first has already updated the tail. */
static int layers(candidate **order, int n)
{
  double tail[POOL_LIMIT];
  int i, count = 0;
  qsort(order, n, sizeof *order, compare_point);
  for (i = 0; i < n; ++i) {
    candidate *p = order[i];
    int lo = 0, hi = count;
    if (i && p->x == order[i-1]->x && p->y == order[i-1]->y) {
      p->rank = order[i-1]->rank;
      continue;
    }
    while (lo < hi) {
      int mid = (lo + hi) / 2;
      if (tail[mid] <= p->y) lo = mid + 1;
      else hi = mid;
    }
    p->rank = lo;
    tail[lo] = p->y;
    if (lo == count) ++count;
  }
  return count;
}

/* Within a two-objective front ascending x also gives descending y. */
static void crowd(candidate **f, int n)
{
  int i;
  double dx = f[n-1]->x - f[0]->x, dy = f[0]->y - f[n-1]->y;
  if (n <= 2 || dx > 0 || dy > 0)
    f[0]->crowding = f[n-1]->crowding = HUGE_VAL;
  for (i = 1; i < n-1; ++i) {
    if (dx > 0) f[i]->crowding += (f[i+1]->x - f[i-1]->x) / dx;
    if (dy > 0) f[i]->crowding += (f[i-1]->y - f[i+1]->y) / dy;
  }
}

static void farthest(candidate **f, int n, int target)
{
  double nearest[POOL_LIMIT];
  double dx = f[n-1]->x - f[0]->x, dy = f[0]->y - f[n-1]->y;
  int i, k, pick = 0;
  for (i = 0; i < n; ++i) nearest[i] = HUGE_VAL;
  for (k = 0; k < target; ++k) {
    candidate *p = f[pick];
    double best = -1;
    p->keep = 1;
    for (i = 0; i < n; ++i) {
      double x, y, d;
      if (f[i]->keep) continue;
      x = dx ? (p->x - f[i]->x) / dx : 0;
      y = dy ? (p->y - f[i]->y) / dy : 0;
      d = x*x + y*y;
      if (d < nearest[i]) nearest[i] = d;
      if (nearest[i] > best) {
        best = nearest[i];
        pick = i;
      }
    }
  }
}

int bounded_select(candidate *pool, int size, int target, policy mode)
{
  candidate *order[POOL_LIMIT], *front[POOL_LIMIT];
  int i, rank, count, left = target;
  if (!pool || target <= 0 || target > size || size > POOL_LIMIT || mode == NATIVE) return 0;
  for (i = 0; i < size; ++i) {
    if (!isfinite(pool[i].x) || !isfinite(pool[i].y)) return 0;
    order[i] = pool+i;
    pool[i].crowding = 0;
    pool[i].keep = 0;
  }
  count = layers(order, size);
  for (rank = 0; rank < count; ++rank) {
    int n = 0;
    for (i = 0; i < size; ++i)
      if (order[i]->rank == rank) front[n++] = order[i];
    crowd(front, n);
    /* Scalar fill can retain parents from any layer. Their tournaments
     * need distances computed within each original layer. */
    if (mode == HYBRID && rank > 0) continue;
    if (mode == MAXIMIN || mode == HYBRID) {
      if (n > left) farthest(front, n, left);
      else {
        for (i = 0; i < n; ++i) front[i]->keep = 1;
        for (i = 0; n < target; ++i)
          if (!pool[i].keep) {
            pool[i].keep = 1;
            ++n;
          }
      }
      if (mode == HYBRID && n <= target) {
        left = 0;
        continue;
      }
      return 1;
    }
    if (mode == HYBRID_RANK && n > left) {
      farthest(front, n, left);
      return 1;
    }
    if (n > left) qsort(front, n, sizeof *front, compare_crowding);
    for (i = 0; i < n && left; ++i, --left) front[i]->keep = 1;
    if (!left) break;
  }
  return left == 0;
}
