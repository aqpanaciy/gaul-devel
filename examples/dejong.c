/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Five real-valued minimisation problems. See docs/classic-examples.md
 * for the variant of each function, including the F4 noise convention. */
#include <gaul.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _OPENMP
#include <omp.h>
#endif

typedef struct {
  int number, dimensions;
  double bound;
} problem;

static const problem suite[] = {
  {1, 3, 5.12}, {2, 2, 2.048}, {3, 5, 5.12}, {4, 30, 1.28}, {5, 2, 65.536}
};

typedef struct {
  const problem *task;
  ga_mt19937 *noise;
} experiment;

static double sixth(double x)
{
  double cube = x*x*x;
  return cube*cube;
}

/* Return the deterministic part of the objective, including for F4. */
static double loss(const problem *p, const double *x)
{
  double value = 0;
  int i;
  for (i = 0; i < p->dimensions; ++i)
    if (!(fabs(x[i]) <= p->bound)) die("De Jong coordinate outside domain");
  switch (p->number) {
  case 1:
    for (i = 0; i < p->dimensions; ++i) value += x[i]*x[i];
    return value;
  case 2: {
    double a = x[1]-x[0]*x[0], b = 1-x[0];
    return 100*a*a+b*b;
  }
  case 3:
    for (i = 0; i < p->dimensions; ++i) value += floor(x[i]);
    return value;
  case 4:
    for (i = 0; i < p->dimensions; ++i) {
      double square = x[i]*x[i];
      value += (i+1)*square*square;
    }
    return value;
  default: /* F5, five columns per row, x varies fastest. */
    for (i = 0; i < 25; ++i) {
      double dx = x[0] - 16*(i%5-2), dy = x[1] - 16*(i/5-2);
      value += 1.0/(i+1+sixth(dx)+sixth(dy));
    }
    return 1.0/(0.002+value);
  }
}

/* One independent standard normal per F4 evaluation. 1-u avoids log(0). */
static double normal(ga_mt19937 *rng)
{
  double u, v;
  if (!ga_mt19937_uniform(rng, &u) || !ga_mt19937_uniform(rng, &v))
    die("No De Jong noise stream");
  return sqrt(-2*log(1-u))*cos(6.283185307179586*v);
}

static boolean score(population *pop, entity *e)
{
  const experiment *run = ga_population_get_data(pop);
  double value = loss(run->task, e->chromosome[0]);
  if (run->task->number == 4) value += normal(run->noise);
  e->fitness = -value; /* GAUL maximises fitness. */
  return TRUE;
}

static void mutate(population *pop, entity *parent, entity *child)
{
  double *x = child->chromosome[0];
  unsigned axis = random_int(pop->len_chromosomes);
  ga_entity_copy_all_chromosomes(pop, child, parent);
  x[axis] = random_double_range(pop->allele_min_double, pop->allele_max_double);
}

static void search(const problem *p, ga_mt19937 *rng)
{
  experiment run = {p, rng};
  population *pop;
  entity *best;
  double *x;
  int i;
  random_seed(185385);
  pop = ga_genesis_double(64, 1, p->dimensions, NULL, NULL, NULL, NULL,
      score, ga_seed_double_random, NULL, ga_select_one_bestof2, ga_select_two_bestof2,
      mutate, ga_crossover_double_singlepoints, NULL, &run);
  if (!pop) die("Unable to create De Jong population");
  ga_population_set_allele_min_double(pop, -p->bound);
  ga_population_set_allele_max_double(pop, p->bound);
  ga_population_set_parameters(pop, GA_SCHEME_DARWIN,
      p->number == 4 ? GA_ELITISM_RESCORE_PARENTS : GA_ELITISM_PARENTS_SURVIVE,
      0.8, 0.2, 0.0);
  ga_evolution(pop, 100);
  best = ga_get_entity_from_rank(pop, 0);
  x = best->chromosome[0];
  printf("F%d observed=%.17g loss=%.17g x=", p->number, -best->fitness, loss(p, x));
  for (i = 0; i < p->dimensions; ++i) printf("%s%.17g", i ? "," : "", x[i]);
  putchar('\n');
  ga_extinction(pop);
}

int main(void)
{
  const double points[5][30] = {
    {1, -2, 3}, {-1, 2}, {-1.25, -0.5, 0, 0.5, 1.25}, {1, -0.5}, {-32, -32}
  };
  ga_mt19937 *rng = ga_mt19937_create(5489);
  int i;
  if (!rng) return EXIT_FAILURE;
#ifdef _OPENMP
  /* The F4 callback advances one stream in evaluation order. */
  omp_set_num_threads(1);
#endif
  for (i = 0; i < 5; ++i) printf("F%d check=%.17g\n", i+1, loss(&suite[i], points[i]));
  printf("F4 noise");
  for (i = 0; i < 3; ++i) printf(" %.17g", normal(rng));
  putchar('\n');
  ga_mt19937_seed(rng, 5489);
  for (i = 0; i < 5; ++i) search(&suite[i], rng);
  ga_mt19937_destroy(rng);
  return EXIT_SUCCESS;
}
