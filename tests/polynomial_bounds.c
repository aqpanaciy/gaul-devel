/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../examples/polynomial_bounds.h"

int main(void)
{
  static const double cases[][2] = {
    {-8.25, 1.75}, {-4.0, 0.0}, {-0.25, 1.75}, {0.0, 0.0},
    {0.75, 0.75}, {2.0, 2.0}, {2.25, 0.25}, {6.0, 2.0}, {8.25, 0.25}
  };
  population *pop;
  entity *parent, *child;
  size_t i;
  for (i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i)
    if (polynomial_wrap(cases[i][0]) != cases[i][1]) return EXIT_FAILURE;

  random_seed(185200);
  pop = ga_genesis_double(2, 1, 4, NULL, NULL, NULL, NULL, NULL,
                          ga_seed_double_random, NULL, NULL, NULL,
                          polynomial_mutate, NULL, NULL, NULL);
  polynomial_set_bounds(pop);
  if (ga_population_get_allele_min_double(pop) != 0.0 ||
      ga_population_get_allele_max_double(pop) != 2.0) return EXIT_FAILURE;
  parent = ga_get_free_entity(pop);
  child = ga_get_free_entity(pop);
  for (i = 0; i < 10000; ++i)
    {
    ga_seed_double_random(pop, parent);
    polynomial_check_bounds(parent);
    polynomial_mutate(pop, parent, child);
    polynomial_check_bounds(child);
    }
  ga_extinction(pop);
  return EXIT_SUCCESS;
}
