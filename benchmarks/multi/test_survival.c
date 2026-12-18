/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "survival.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", \
    __FILE__, __LINE__, #test); return 1; } } while (0)

/* Independent oracle: peel successive fronts by exhaustive dominance. */
static int verify(candidate *points, int n, int target)
{
  int rank[POOL_LIMIT], i, j, layer, removed = 0, selected = 0;
  for (i = 0; i < n; ++i) rank[i] = -1;
  for (layer = 0; removed < n; ++layer) {
    for (i = 0; i < n; ++i) {
      if (rank[i] >= 0) continue;
      for (j = 0; j < n; ++j) {
        if (rank[j] >= 0 && rank[j] < layer) continue;
        if (points[j].x <= points[i].x && points[j].y <= points[i].y &&
            (points[j].x < points[i].x || points[j].y < points[i].y)) break;
      }
      if (j == n) {
        rank[i] = layer;
        ++removed;
      }
    }
  }
  CHECK(bounded_select(points, n, target, FRONTS));
  for (i = 0; i < n; ++i) {
    CHECK(points[i].rank == rank[i]);
    if (points[i].keep) {
      ++selected;
      for (j = 0; j < n; ++j)
        CHECK(points[j].keep || !crowded_better(points+j, points+i));
    }
  }
  CHECK(selected == target);
  return 0;
}

static int same_selection(const candidate *input, int n, int target)
{
  candidate scan[POOL_LIMIT], heap[POOL_LIMIT];
  const policy modes[] = { MAXIMIN, HYBRID, HYBRID_RANK };
  int i, m;
  for (m = 0; m < 3; ++m) {
    memcpy(scan, input, n*sizeof *scan);
    memcpy(heap, input, n*sizeof *heap);
    CHECK(bounded_select(scan, n, target, modes[m]));
    CHECK(interval_select(heap, n, target, modes[m]));
    for (i = 0; i < n; ++i) {
      CHECK(scan[i].keep == heap[i].keep);
      CHECK(scan[i].rank == heap[i].rank);
      CHECK(scan[i].crowding == heap[i].crowding);
    }
  }
  return 0;
}

int main(void)
{
  candidate p[POOL_LIMIT] = {{0}};
  unsigned state = 17;
  int i, j;
  CHECK(!bounded_select(p, 0, 0, MAXIMIN));
  CHECK(!bounded_select(p, 2, 3, FRONTS));
  CHECK(!bounded_select(p, POOL_LIMIT+1, 1, FRONTS));
  CHECK(same_selection(p, POOL_LIMIT, 100) == 0);
  CHECK(bounded_select(p, 5, 2, FRONTS));
  CHECK(p[0].keep && p[1].keep && !p[2].keep && p[0].crowding == 0);
  CHECK(bounded_select(p, 5, 2, MAXIMIN));
  CHECK(p[0].keep && p[1].keep);
  for (i = 0; i < 5; ++i) {
    p[i].x = i;
    p[i].y = 400-100*i;
  }
  CHECK(bounded_select(p, 5, 3, FRONTS));
  CHECK(p[0].keep && p[1].keep && p[4].keep);
  CHECK(isinf(p[0].crowding) && isinf(p[4].crowding) && p[1].crowding == 1);
  CHECK(bounded_select(p, 5, 3, MAXIMIN));
  CHECK(p[0].keep && p[2].keep && p[4].keep);
  CHECK(bounded_select(p, 5, 3, HYBRID));
  CHECK(p[0].keep && p[2].keep && p[4].keep && p[2].crowding == 1);
  CHECK(bounded_select(p, 5, 3, HYBRID_RANK));
  CHECK(p[0].keep && p[2].keep && p[4].keep);
  {
    /* A third-layer point has better scalar fitness than a second-layer
     * extreme. Only the scalar-fill hybrid keeps it. */
    candidate q[] = {{0,0}, {1,1}, {2,2}, {0,5}, {5,0}};
    CHECK(bounded_select(q, 5, 3, HYBRID));
    CHECK(q[0].keep && q[1].keep && q[2].keep && !q[3].keep && !q[4].keep);
    CHECK(q[1].rank == 1 && q[1].crowding == 2);
    CHECK(q[2].rank == 2 && isinf(q[2].crowding));
    CHECK(bounded_select(q, 5, 3, HYBRID_RANK));
    CHECK(q[0].keep && !q[1].keep && !q[2].keep && q[3].keep && q[4].keep);
  }
  p[1] = p[0];
  CHECK(bounded_select(p, 5, 4, MAXIMIN));
  CHECK(!p[1].keep && p[0].keep && p[2].keep && p[3].keep && p[4].keep);
  p[0].x = p[0].y = 0;
  CHECK(bounded_select(p, 5, 2, MAXIMIN));
  CHECK(p[0].keep && p[1].keep);
  p[0].x = NAN;
  CHECK(!bounded_select(p, 5, 2, FRONTS));
  for (i = 1; i <= 290; i += 17) {
    for (j = 0; j < i; ++j) {
      state = 1664525u*state + 1013904223u;
      p[j].x = (state >> 16) % 17;
      p[j].y = (state >> 8) % 23;
    }
    CHECK(verify(p, i, i/3+1) == 0);
    CHECK(same_selection(p, i, i/3+1) == 0);
  }
  /* Every prefix on a tied, duplicated front and a curved front. */
  for (j = 0; j < POOL_LIMIT; ++j) {
    p[j].x = j/2;
    p[j].y = -p[j].x;
  }
  for (i = 1; i <= 63; ++i) CHECK(same_selection(p, 63, i) == 0);
  CHECK(same_selection(p, POOL_LIMIT, 100) == 0);
  for (j = 0; j < POOL_LIMIT; ++j) {
    p[j].x = j*j;
    p[j].y = 1.0/(j+1);
  }
  for (i = 1; i <= 63; ++i) CHECK(same_selection(p, 63, i) == 0);
  CHECK(same_selection(p, POOL_LIMIT, 100) == 0);
  CHECK(same_selection(p, POOL_LIMIT, 1000) == 0);
  return 0;
}
