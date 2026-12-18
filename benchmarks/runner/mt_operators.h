/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The five operators from examples/onemax_mt19937.c with variable length. */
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
  for (i = 0; i < pop->len_chromosomes; ++i) {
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
  if (pop->orig_size < 1) return TRUE;
  *parent = tournament(pop);
  return ++pop->select_state > pop->orig_size * pop->mutation_ratio;
}

static boolean select_two(population *pop, entity **mother, entity **father)
{
  entity *challenger;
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
  int a = draw(pop, pop->len_chromosomes), b;
  do {
    b = draw(pop, pop->len_chromosomes);
  } while (b == a);
  if (a > b) {
    int tmp = a;
    a = b;
    b = tmp;
  }
  ga_bit_clone(daughter->chromosome[0], father->chromosome[0], pop->len_chromosomes);
  ga_bit_clone(son->chromosome[0], mother->chromosome[0], pop->len_chromosomes);
  ga_bit_copy(daughter->chromosome[0], mother->chromosome[0], a, a, b - a);
  ga_bit_copy(son->chromosome[0], father->chromosome[0], a, a, b - a);
}

static void mutate(population *pop, entity *parent, entity *child)
{
  int chromosome = draw(pop, pop->num_chromosomes);
  int bit = draw(pop, pop->len_chromosomes);
  ga_bit_clone(child->chromosome[chromosome], parent->chromosome[chromosome], pop->len_chromosomes);
  ga_copy_data(pop, child, NULL, chromosome);
  ga_bit_invert(child->chromosome[chromosome], bit);
}
