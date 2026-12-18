/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Standalone DE experiment. Keep the public GAUL operators unchanged. */
#ifndef BENCHMARK_ADAPTIVE_H
#define BENCHMARK_ADAPTIVE_H
#include <gaul.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tasks.h"
#include "rotation.h"
#include "basis.h"

enum { N = 100, D = ROT_DIM, H = 100, GENERATIONS = 999 };
enum control { FIXED, JDE, JADE, SHADE };
enum mutation { RAND_ONE, TOP_FIVE, VARIABLE_TOP };
typedef struct {
  const char *name;
  enum control mode;
  enum mutation donor;
  double f, cr;
} profile;
static const profile profiles[] = {
  {"base", FIXED, RAND_ONE, .8, .9},
  {"grid", FIXED, RAND_ONE, .35, .1},
  {"rosen", FIXED, RAND_ONE, .5, .9},
  {"center", FIXED, RAND_ONE, .5, .5},
  {"jde", JDE, RAND_ONE, .5, .9},
  {"jade-rand", JADE, RAND_ONE, .5, .5},
  {"shade-rand", SHADE, RAND_ONE, .5, .5},
  {"fixed-top", FIXED, TOP_FIVE, .5, .5},
  {"fixed-var", FIXED, VARIABLE_TOP, .5, .5},
  {"jade", JADE, TOP_FIVE, .5, .5},
  {"shade", SHADE, VARIABLE_TOP, .5, .5}
};

typedef struct { double f, cr; } pair;
typedef struct { double x[D], value; pair params; } member;
typedef struct { double weight, f, square, cr; } successes;

static double uniform_open(void)
{
  return (random_rand() + .5) / 4294967296.0;
}

static pair sample(enum control mode, pair parent, const pair *memory)
{
  pair p = parent;
  if (mode == JDE) {
    if (uniform_open() < .1) p.f = .1 + .9 * uniform_open();
    if (uniform_open() < .1) p.cr = uniform_open();
  } else if (mode == JADE || mode == SHADE) {
    const double pi = 3.14159265358979323846;
    pair m = memory[mode == JADE ? 0 : random_int(H)];
    double radius = sqrt(-2 * log(uniform_open()));
    p.cr = m.cr + .1 * radius * cos(2 * pi * uniform_open());
    if (p.cr < 0) p.cr = 0;
    if (p.cr > 1) p.cr = 1;
    do p.f = m.f + .1 * tan(pi * (uniform_open() - .5)); while (p.f <= 0);
    if (p.f > 1) p.f = 1;
  }
  return p;
}

static void record(successes *s, pair p, double weight)
{
  s->weight += weight;
  s->f += weight * p.f;
  s->square += weight * p.f * p.f;
  s->cr += weight * p.cr;
}

static void update(enum control mode, pair *memory, int *slot, successes s)
{
  /* At subnormal gains the weighted products may round to zero even
   * while the total gain is positive. Retain the previous memory. */
  if (s.weight < DBL_MIN || !s.f || !s.square) return;
  if (mode == JADE) {
    memory->f = .9 * memory->f + .1 * (s.square / s.f);
    memory->cr = .9 * memory->cr + .1 * (s.cr / s.weight);
  } else if (mode == SHADE) {
    memory[*slot].f = s.square / s.f;
    memory[*slot].cr = s.cr / s.weight;
    *slot = (*slot + 1) % H;
  }
}

/* Preserve the persistent partial shuffle and draw order of ga_de.c. */
static void pick(int *perm, int target, int count)
{
  int j, k, tmp;
  for (j = 0; j < 3; ++j) {
    do k = j + random_int(count-j); while (perm[k] == target);
    tmp = perm[j];
    perm[j] = perm[k];
    perm[k] = tmp;
  }
}

static void mutate(member *child, const member *pop, int count, int i, int n,
                   enum mutation donor, int *perm, const int *order,
                   const member *archive, int size, const frame *axes)
{
  int step, k = random_int(n);
  const double *a, *b, *c;
  pair p = child->params;
  if (donor == RAND_ONE) {
    pick(perm, i, count);
    a = pop[perm[0]].x;
    b = pop[perm[1]].x;
    c = pop[perm[2]].x;
  } else {
    int r1, r2, top = donor == TOP_FIVE ? (count+10)/20 :
                     (int)(2.5 + (count/5.0-2) * uniform_open());
    a = pop[order[random_int(top)]].x;
    do r1 = random_int(count); while (r1 == i);
    do r2 = random_int(count + size); while (r2 == i || r2 == r1);
    b = pop[r1].x;
    c = r2 < count ? pop[r2].x : archive[r2-count].x;
  }
  if (axes) {
    double delta[D];
    int mask[D];
    for (step = 0; step < n; ++step) {
      double base = pop[i].x[k] + p.f * (a[k] - pop[i].x[k]);
      delta[k] = (base + p.f * (b[k] - c[k])) - pop[i].x[k];
      mask[k] = !step || random_boolean_prob(p.cr);
      k = (k + 1) % n;
    }
    project_step(child->x, delta, axes, mask, n);
    return;
  }
  for (step = 0; step < n; ++step) {
    if (!step || random_boolean_prob(p.cr)) {
      double base = donor == RAND_ONE ? a[k] :
          pop[i].x[k] + p.f * (a[k] - pop[i].x[k]);
      child->x[k] = base + p.f * (b[k] - c[k]);
    }
    k = (k + 1) % n;
  }
}

#endif
