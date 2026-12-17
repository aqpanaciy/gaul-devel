/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GAUL_POLYNOMIAL_BOUNDS_H
#define GAUL_POLYNOMIAL_BOUNDS_H

#include "gaul.h"
#include <math.h>

#define POLYNOMIAL_WIDTH 2.0

static void polynomial_set_bounds(population *pop)
{
  ga_population_set_allele_min_double(pop, 0.0);
  ga_population_set_allele_max_double(pop, POLYNOMIAL_WIDTH);
}

/* Drift already wraps once. Finish longer jumps without changing either
 * endpoint or consuming any more random numbers. */
static double polynomial_wrap(double x)
{
  if (x > POLYNOMIAL_WIDTH)
    {
    x = fmod(x, POLYNOMIAL_WIDTH);
    return x == 0.0 ? POLYNOMIAL_WIDTH : x;
    }
  if (x < 0.0)
    {
    x = fmod(x, POLYNOMIAL_WIDTH);
    if (x < 0.0) x += POLYNOMIAL_WIDTH;
    }
  return x;
}

static void polynomial_mutate(population *pop, entity *parent, entity *child)
{
  double *x;
  int i;
  ga_mutate_double_singlepoint_drift(pop, parent, child);
  x = (double *)child->chromosome[0];
  for (i = 0; i < pop->len_chromosomes; ++i)
    x[i] = polynomial_wrap(x[i]);
}

/* Fail before taking powers. SA does not inspect the evaluator's return. */
static void polynomial_check_bounds(const entity *candidate)
{
  const double *x = (const double *)candidate->chromosome[0];
  int i;
  for (i = 0; i < 4; ++i)
    if (!(x[i] >= 0.0 && x[i] <= POLYNOMIAL_WIDTH))
      die("Polynomial coordinate outside [0,2].");
}

#endif
