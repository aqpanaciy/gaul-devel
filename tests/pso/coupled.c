/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Paired public PSO study. The solver sees only bounded objective calls. */
#include <gaul.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "coupled line %d\n", __LINE__); exit(1); } } while (0)
enum { DIM = 40, BUDGET = 100000 };
typedef struct {
  double q[DIM][DIM], weight[DIM], shift[DIM];
  int task;
  unsigned calls, hit;
} problem;

static double loss(const problem *p, const double *x, size_t n)
{
  double z[DIM], y[DIM], value = 0;
  size_t i, j;
  for (j = 0; j < n; ++j) {
    CHECK(x[j] >= -5 && x[j] <= 5);
    z[j] = x[j]-p->shift[j];
  }
  for (i = 0; i < n; ++i) {
    double v = 0;
    for (j = 0; j < n; ++j) v += p->q[i][j]*z[j];
    if (p->task == 0) y[i] = 1+v;
    else if (p->task == 1) value += p->weight[i]*v*v;
    else value += v*v+10*(1-cos(6.283185307179586*v));
  }
  if (p->task == 0) {
    for (i = 1; i < n; ++i) {
      double a = y[i]-y[i-1]*y[i-1], b = 1-y[i-1];
      value += 100*a*a+b*b;
    }
  }
  return value;
}

static double score(const double *x, size_t n, void *data)
{
  problem *p = data;
  double value = loss(p, x, n);
  ++p->calls;
  if (!p->hit && value <= 1e-6) p->hit = p->calls;
  return value;
}

static void trial(problem *p, size_t n, unsigned seed, ga_pso_restart restart, int local)
{
  double lo[DIM], hi[DIM], point[DIM], initial;
  ga_pso_context *c;
  ga_pso_options o;
  ga_pso_result r;
  uint64_t probes, accepted;
  unsigned i, spent = 0;
  for (i = 0; i < n; ++i) { lo[i] = -5; hi[i] = 5; }
  p->calls = p->hit = 0;
  CHECK(ga_pso_defaults(&o, GA_PSO_SELECTED) == GA_PSO_OK);
  o.seed = seed;
  o.restart = restart;
  CHECK(ga_pso_create(&c, n, lo, hi, score, p, &o) == GA_PSO_OK);
  CHECK(ga_pso_step(c) == GA_PSO_OK && p->calls == 20);
  CHECK(ga_pso_get_result(c, &r, point, n) == GA_PSO_OK);
  initial = r.best_value;
  if (local) {
    /* Jump can cross multiple milestones. Finish its pass, then catch up.
     * Reserve 4000 swarm calls so even the last 2020-call pass fits. */
    for (i = 1; i <= 100; ++i) {
      while (p->calls-spent < 760*i) CHECK(ga_pso_step(c) == GA_PSO_OK);
      CHECK(ga_pso_refine(c, local == 1 ? GA_LOCAL_HILL : GA_LOCAL_SIMPLEX,
                          0.1, 200) == GA_PSO_OK);
      spent += 200;
    }
  }
  CHECK(p->calls <= BUDGET && ga_pso_run(c, BUDGET-p->calls) == GA_PSO_OK);
  CHECK(ga_pso_get_result(c, &r, point, n) == GA_PSO_OK);
  CHECK(ga_pso_get_jump_counts(c, &probes, &accepted) == GA_PSO_OK);
  CHECK(r.evaluations == BUDGET && p->calls == BUDGET && r.best_value == loss(p, point, n));
  printf("%.17g,%.17g,%u,%u,%u,%u,%u,%u\n", initial, r.best_value, p->hit,
         p->calls, spent, (unsigned)r.restarts, (unsigned)probes, (unsigned)accepted);
  ga_pso_destroy(c);
}

int main(void)
{
  problem p = {0};
  int n, i, j, k, m, l;
  unsigned seed;
  const ga_pso_restart modes[] = {GA_PSO_NO_RESTART, GA_PSO_ELITE, GA_PSO_JUMP};
  CHECK(scanf("%d%d%u", &n, &p.task, &seed) == 3 && (n == 20 || n == 40)
        && p.task >= 0 && p.task < 3);
  for (i = 0; i < n; ++i) {
    p.weight[i] = pow(1e6, (double)i/(n-1));
    p.shift[i] = p.task == 0 ? 1 : p.task == 1 ? 0 : (i%2 ? -1.25 : 1.25);
    for (j = 0; j < n; ++j) CHECK(scanf("%lf", &p.q[i][j]) == 1);
    for (j = 0; j <= i; ++j) {
      double dot = 0;
      for (k = 0; k < n; ++k) dot += p.q[i][k]*p.q[j][k];
      CHECK(fabs(dot-(i == j)) < 1e-12);
    }
  }
  CHECK(loss(&p, p.shift, n) == 0);
  for (m = 0; m < 3; ++m)
    for (l = 0; l < 3; ++l) trial(&p, n, seed, modes[m], l);
  return 0;
}
