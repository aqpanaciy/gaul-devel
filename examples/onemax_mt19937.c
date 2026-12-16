/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Sequential OneMax with an application-owned stream for all five operators. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>

enum { BITS = 64, GENERATIONS = 100 };
typedef struct {
  ga_mt19937 *rng;
  unsigned int seeded, pairs, crosses, singles, mutations;
} onemax_run;

static onemax_run *context(population *pop)
{
  return (onemax_run *)ga_population_get_data(pop);
}

static int draw(population *pop, int bound)
{
  uint32_t value;
  if (bound <= 0 || !ga_mt19937_bounded(context(pop)->rng, (uint32_t)bound, &value))
    die("Invalid OneMax draw");
  return (int)value;
}

static boolean seed_bits(population *pop, entity *adam)
{
  int i;
  ++context(pop)->seeded;
  for (i = 0; i < BITS; ++i) {
    if (draw(pop, 2)) ga_bit_set(adam->chromosome[0], i);
    else ga_bit_clear(adam->chromosome[0], i);
  }
  return TRUE;
}

static entity *candidate(population *pop)
{
  return pop->entity_iarray[draw(pop, pop->orig_size)];
}

static entity *tournament(population *pop)
{
  entity *first = candidate(pop);
  entity *second = candidate(pop);
  return second->fitness > first->fitness ? second : first;
}

static boolean select_one(population *pop, entity **parent)
{
  ++context(pop)->singles;
  if (pop->orig_size < 1) return TRUE;
  *parent = tournament(pop);
  return ++pop->select_state > pop->orig_size * pop->mutation_ratio;
}

static boolean select_two(population *pop, entity **mother, entity **father)
{
  entity *challenger;
  ++context(pop)->pairs;
  if (pop->orig_size < 2) return TRUE;
  *mother = tournament(pop);
  do {
    *father = candidate(pop);
  } while (*father == *mother);
  challenger = candidate(pop);
  if (challenger != *mother && challenger->fitness > (*father)->fitness)
    *father = challenger;
  return ++pop->select_state > pop->orig_size * pop->crossover_ratio;
}

static void crossover(population *pop, entity *mother, entity *father,
                      entity *daughter, entity *son)
{
  int a = draw(pop, BITS), b;
  ++context(pop)->crosses;
  do {
    b = draw(pop, BITS);
  } while (b == a);
  if (a > b) {
    int tmp = a;
    a = b;
    b = tmp;
  }
  ga_bit_clone(daughter->chromosome[0], father->chromosome[0], BITS);
  ga_bit_clone(son->chromosome[0], mother->chromosome[0], BITS);
  ga_bit_copy(daughter->chromosome[0], mother->chromosome[0], a, a, b - a);
  ga_bit_copy(son->chromosome[0], father->chromosome[0], a, a, b - a);
}

static void mutate(population *pop, entity *parent, entity *child)
{
  int chromosome = draw(pop, pop->num_chromosomes);
  int bit = draw(pop, BITS);
  ++context(pop)->mutations;
  ga_bit_clone(child->chromosome[chromosome], parent->chromosome[chromosome], BITS);
  ga_copy_data(pop, child, NULL, chromosome);
  ga_bit_invert(child->chromosome[chromosome], bit);
}

static boolean score(population *pop, entity *item)
{
  int i;
  (void)pop;
  item->fitness = 0;
  for (i = 0; i < BITS; ++i)
    if (ga_bit_get(item->chromosome[0], i)) item->fitness += 1;
  return TRUE;
}

static boolean report(int generation, population *pop)
{
  entity *best = ga_get_entity_from_rank(pop, 0);
  int i;
  printf("%d %.0f ", generation, best->fitness);
  for (i = 0; i < BITS; ++i)
    putchar(ga_bit_get(best->chromosome[0], i) ? '1' : '0');
  putchar('\n');
  return TRUE;
}

int main(void)
{
  onemax_run run = {0};
  population *pop;
  int generations;
  random_state saved;
  unsigned int continuation[1000];
  int i, verify = getenv("GAUL_EXAMPLE_SMOKE") != NULL;
  if (verify) {
    random_seed(1);
    saved = random_get_state();
  }

  run.rng = ga_mt19937_create(12345678u);
  if (!run.rng) return EXIT_FAILURE;
  pop = ga_genesis_bitstring(100, 1, BITS, report, NULL, NULL, NULL,
      score, seed_bits, NULL, select_one, select_two, mutate, crossover, NULL, &run);
  if (!pop) {
    ga_mt19937_destroy(run.rng);
    return EXIT_FAILURE;
  }
  ga_population_set_parameters(pop, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_DIE,
                               0.9, 0.1, 0.0);
  generations = ga_evolution(pop, GENERATIONS);
  ga_extinction(pop);
  ga_mt19937_destroy(run.rng);

  if (verify) {
    for (i = 0; i < 1000; ++i) continuation[i] = random_rand();
    random_set_state(saved);
    for (i = 0; i < 1000; ++i)
      if (random_rand() != continuation[i]) {
        fprintf(stderr, "OneMax changed the default stream\n");
        return EXIT_FAILURE;
      }
  }
  return generations == GENERATIONS && run.seeded && run.pairs && run.crosses &&
         run.singles && run.mutations ? EXIT_SUCCESS : EXIT_FAILURE;
}
