/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Measure native iteration costs. This is not a fixed-budget quality run. */
#include <gaul.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tasks.h"

typedef struct {
  real_task task;
  int evaluations, gradients, probes, numerical;
} cost;

static boolean start(population *pop, entity *item)
{
  double *x = item->chromosome[0];
  int i;
  for (i = 0; i < pop->len_chromosomes; ++i) x[i] = 1.0;
  return TRUE;
}

static boolean score(population *pop, entity *item)
{
  cost *c = ga_population_get_data(pop);
  double *x = item->chromosome[0];
  real_clip(&c->task, x);
  ++c->evaluations;
  item->fitness = -real_value(&c->task, x, c->task.n);
  if (!isfinite(item->fitness)) exit(EXIT_FAILURE);
  return TRUE;
}

static double gradient(population *pop, entity *item, double *x, double *g)
{
  cost *c = ga_population_get_data(pop);
  double norm = 0, probe[20];
  int i, n = c->task.n;
  (void)item;
  ++c->gradients;
  memcpy(probe, x, n*sizeof(double));
  for (i = 0; i < n; ++i) {
    if (c->numerical) {
      double left = fmax(c->task.lo, x[i]-1e-6);
      double right = fmin(c->task.hi, x[i]+1e-6);
      double a, b;
      probe[i] = left;
      a = real_value(&c->task, probe, n);
      probe[i] = right;
      b = real_value(&c->task, probe, n);
      probe[i] = x[i];
      c->probes += 2;
      g[i] = (a-b)/(right-left);
    } else g[i] = -2*x[i];
    norm += g[i]*g[i];
  }
  return sqrt(norm/n);
}

int main(void)
{
  const int sizes[] = {2, 5, 10, 20};
  const char *names[] = {"sa", "simplex", "sd_exact", "sd_numeric"};
  int i, m;
  puts("dimension,method,iterations,objective_callbacks,gradients,probes,total_calls");
  for (i = 0; i < 4; ++i) for (m = 0; m < 4; ++m) {
    cost c = {0};
    int steps, n = sizes[i];
    population *pop;
    random_seed(185310);
    if (!real_init(&c.task, "sphere", n)) return EXIT_FAILURE;
    pop = ga_genesis_double(100, 1, n, NULL, NULL, NULL, NULL, score, start,
        NULL, NULL, NULL, ga_mutate_double_singlepoint_drift, NULL, NULL, &c);
    ga_population_set_allele_min_double(pop, c.task.lo);
    ga_population_set_allele_max_double(pop, c.task.hi);
    if (m == 0) {
      ga_population_set_sa_parameters(pop, ga_sa_boltzmann_acceptance, 100, 0, 1, 10);
      steps = ga_sa(pop, NULL, 20);
    } else if (m == 1) {
      ga_population_set_simplex_parameters(pop, n, 0.5, NULL, NULL);
      steps = ga_simplex_double(pop, NULL, 20);
    } else {
      c.numerical = m == 3;
      ga_population_set_gradient_parameters(pop, NULL, NULL, gradient, n, 0.1);
      steps = ga_steepestascent_double(pop, NULL, 20);
    }
    ga_extinction(pop);
    if (steps != 20 || (m == 0 && c.evaluations != 21) ||
        (m == 1 && c.evaluations < n+1) || (m >= 2 && c.gradients != 21) ||
        c.probes != (m == 3 ? 2*n*c.gradients : 0)) return EXIT_FAILURE;
    printf("%d,%s,%d,%d,%d,%d,%d\n", n, names[m], steps, c.evaluations,
           c.gradients, c.probes, c.evaluations+c.probes);
  }
  return EXIT_SUCCESS;
}
