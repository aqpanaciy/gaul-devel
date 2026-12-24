/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Melanie Mitchell, An Introduction to Genetic Algorithms (1996), section 1.6.
 * Each allele is a GAUL boolean. The four starting strings are fixed. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>

enum { N = 4, BITS = 8, LIMIT = 100 };
static const char *initial[N] = {"00000110", "11101110", "00100000", "00110100"};

static boolean score(population *pop, entity *e)
{
  const boolean *bits = e->chromosome[0];
  int i;
  e->fitness = 0;
  for (i = 0; i < pop->len_chromosomes; ++i) e->fitness += bits[i] ? 1 : 0;
  return TRUE;
}

/* Fitness-proportional sampling with replacement. An all-zero population
 * has no roulette weights, so give each individual the same chance. */
static entity *parent(population *pop)
{
  unsigned total = 0, ticket;
  int i;
  for (i = 0; i < N; ++i) total += (unsigned)pop->entity_iarray[i]->fitness;
  if (!total) return pop->entity_iarray[random_int(N)];
  ticket = random_int(total);
  for (i = 0; i < N-1; ++i) {
    unsigned weight = (unsigned)pop->entity_iarray[i]->fitness;
    if (ticket < weight) break;
    ticket -= weight;
  }
  return pop->entity_iarray[i];
}

static boolean pair(population *pop, entity **a, entity **b)
{
  if (pop->select_state++ == N/2) return TRUE;
  *a = parent(pop);
  *b = parent(pop);
  return FALSE;
}

/* GAUL's separate mutation phase adds offspring. Mutate the four
 * children here instead, including those copied without crossover. */
static void reproduce(population *pop, entity *a, entity *b, entity *c, entity *d)
{
  const boolean *x = a->chromosome[0], *y = b->chromosome[0];
  boolean *u = c->chromosome[0], *v = d->chromosome[0];
  int i, cut = BITS;
  if (random_boolean_prob(pop->crossover_ratio)) cut = 1+(int)random_int(BITS-1);
  for (i = 0; i < BITS; ++i) {
    u[i] = i < cut ? x[i] : y[i];
    v[i] = i < cut ? y[i] : x[i];
    if (random_boolean_prob(pop->allele_mutation_prob)) u[i] = !u[i];
    if (random_boolean_prob(pop->allele_mutation_prob)) v[i] = !v[i];
  }
}

static boolean report(int generation, population *pop)
{
  entity *best = ga_get_entity_from_rank(pop, 0);
  const boolean *bits = best->chromosome[0];
  int i;
  printf("generation=%d best=", generation);
  for (i = 0; i < BITS; ++i) putchar(bits[i] ? '1' : '0');
  printf(" fitness=%.0f\n", best->fitness);
  return best->fitness < BITS;
}

int main(void)
{
  population *pop;
  int i, j;
  random_seed(185385);
  pop = ga_genesis_boolean(N, 1, BITS, report, NULL, NULL, NULL,
      score, NULL, NULL, ga_select_one_bestof2, pair,
      ga_mutate_boolean_multipoint, reproduce, NULL, NULL);
  if (!pop) return EXIT_FAILURE;
  ga_population_set_parameters(pop, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_DIE,
                               0.7, 0.0, 0.0);
  ga_population_set_allele_mutation_prob(pop, 0.001);
  for (i = 0; i < N; ++i) {
    entity *e = ga_get_free_entity(pop);
    boolean *bits = e->chromosome[0];
    for (j = 0; j < BITS; ++j) bits[j] = initial[i][j] == '1';
    score(pop, e);
    printf("%c %s %.0f\n", 'A'+i, initial[i], e->fitness);
  }
  ga_evolution(pop, LIMIT);
  ga_extinction(pop);
  return EXIT_SUCCESS;
}
