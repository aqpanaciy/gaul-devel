/**********************************************************************
  ga_stats.c
 **********************************************************************

  ga_stats - Statistics routines.
  Copyright ©2000-2009, Stewart Adcock (http://saa.dyndns.org/)
  All rights reserved.

  The latest version of this program should be available at:
  http://gaul.sourceforge.net/

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.  Alternatively, if your project
  is incompatible with the GPL, I will probably agree to requests
  for permission to use the terms of any other license.

  This program is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY WHATSOEVER.

  A full copy of the GNU General Public License should be in the file
  "COPYING" provided with this distribution; if not, see:
  http://www.gnu.org/

 **********************************************************************

  Synopsis:     Convenience statistics functions.

  Includes cumulative on-line and off-line performance summaries.

 **********************************************************************/

#include "gaul.h"
#include <math.h>

/* Built-in constructors have a known storage type. For user-defined
 * storage the caller supplies the layout of each chromosome. */
static int valid_rule(const population *pop, const ga_convergence_rule *rule)
{
  GAchromosome_constructor make = pop->chromosome_constructor;
  if (rule->length <= 0 || rule->length > pop->len_chromosomes) return 0;
  if (rule->kind == GA_ALLELE_DOUBLE) {
    if (!isfinite(rule->abs_tol) || rule->abs_tol < 0 ||
        !isfinite(rule->rel_tol) || rule->rel_tol < 0 || rule->rel_tol > 1) return 0;
  } else if (rule->abs_tol != 0 || rule->rel_tol != 0) return 0;
  if (rule->kind == GA_ALLELE_CUSTOM) return rule->equal != NULL;
  if (rule->equal || rule->kind < GA_ALLELE_INTEGER || rule->kind > GA_ALLELE_DOUBLE)
    return 0;
  if (make == ga_chromosome_integer_allocate) return rule->kind == GA_ALLELE_INTEGER;
  if (make == ga_chromosome_boolean_allocate) return rule->kind == GA_ALLELE_BOOLEAN;
  if (make == ga_chromosome_char_allocate) return rule->kind == GA_ALLELE_CHAR;
  if (make == ga_chromosome_bitstring_allocate) return rule->kind == GA_ALLELE_BIT;
  if (make == ga_chromosome_double_allocate) return rule->kind == GA_ALLELE_DOUBLE;
  return make != ga_chromosome_list_allocate;
}

static int close_alleles(double a, double b, const ga_convergence_rule *r)
{
  double x, y, limit;
  if (a == b) return 1;
  if (!isfinite(a) || !isfinite(b)) return 0;
  x = fabs(a);
  y = fabs(b);
  limit = r->rel_tol * (x > y ? x : y);
  if (limit < r->abs_tol) limit = r->abs_tol;
  /* Avoid overflow in a-b when the signs differ. */
  if ((a < 0) != (b < 0))
    return x > y ? y <= limit-x : x <= limit-y;
  return fabs(a-b) <= limit;
}

static int allele_equal(const ga_convergence_rule *r, const void *a, const void *b, int k)
{
  switch (r->kind) {
    case GA_ALLELE_INTEGER: return ((const int *)a)[k] == ((const int *)b)[k];
    case GA_ALLELE_BOOLEAN: return ((const boolean *)a)[k] == ((const boolean *)b)[k];
    case GA_ALLELE_CHAR: return ((const char *)a)[k] == ((const char *)b)[k];
    case GA_ALLELE_BIT: return ga_bit_get((gaulbyte *)a, k) == ga_bit_get((gaulbyte *)b, k);
    case GA_ALLELE_DOUBLE: return close_alleles(((const double *)a)[k], ((const double *)b)[k], r);
    case GA_ALLELE_CUSTOM: return r->equal(a, b, k, r->userdata);
    default: return -1;
  }
}

GAULFUNC int ga_population_convergence(const population *pop, const ga_convergence_rule *rules,
                                       int rule_count, ga_convergence *result)
{
  ga_convergence stats = {0};
  uint64_t pairs, loci = 0;
  int i, j, c, k;

  if (!pop || !rules || !result || rule_count <= 0 || rule_count != pop->num_chromosomes ||
      pop->size < 0 || pop->size > pop->max_size || (pop->size && !pop->entity_iarray))
    return 0;
  for (c = 0; c < rule_count; ++c) {
    if (!valid_rule(pop, &rules[c])) return 0;
    loci += rules[c].length;
  }
  pairs = pop->size < 2 ? 0 : (uint64_t)pop->size * (pop->size-1) / 2;
  /* Every chromosome has at least one locus, so this covers both products. */
  if (pairs > UINT64_MAX / loci) return 0;
  for (i = 0; i < pop->size; ++i) {
    const entity *item = pop->entity_iarray[i];
    if (!item || !item->chromosome) return 0;
    for (c = 0; c < rule_count; ++c)
      if (!item->chromosome[c]) return 0;
  }
  stats.genotypes.comparisons = pairs;
  stats.chromosomes.comparisons = pairs * rule_count;
  stats.alleles.comparisons = pairs * loci;
  for (i = 1; i < pop->size; ++i) {
    for (j = 0; j < i; ++j) {
      int same_genotype = 1;
      for (c = 0; c < rule_count; ++c) {
        const void *a = pop->entity_iarray[j]->chromosome[c];
        const void *b = pop->entity_iarray[i]->chromosome[c];
        int same_chromosome = 1;
        for (k = 0; k < rules[c].length; ++k) {
          int match = allele_equal(&rules[c], a, b, k);
          if (match == 1) ++stats.alleles.matches;
          else if (match == 0) same_chromosome = 0;
          else return 0;
        }
        if (same_chromosome) ++stats.chromosomes.matches;
        else same_genotype = 0;
      }
      if (same_genotype) ++stats.genotypes.matches;
    }
  }
  stats.genotypes.fraction = pairs ? (double)stats.genotypes.matches / pairs : NAN;
  stats.chromosomes.fraction = pairs ? (double)stats.chromosomes.matches / stats.chromosomes.comparisons : NAN;
  stats.alleles.fraction = pairs ? (double)stats.alleles.matches / stats.alleles.comparisons : NAN;
  *result = stats;
  return 1;
}

static int valid_direction(ga_stats_direction direction)
{
  return direction == GA_STATS_MINIMIZE || direction == GA_STATS_MAXIMIZE;
}

GAULFUNC int ga_fitness_history_reset(ga_fitness_history *history, ga_stats_direction direction)
{
  ga_fitness_history empty = {0};
  if (!history || !valid_direction(direction)) return 0;
  empty.direction = direction;
  *history = empty;
  return 1;
}

static double update_mean(double mean, double value, uint64_t count)
{
  double n = (double)count;
  /* Opposite signs can overflow value - mean, even for finite inputs. */
  if ((mean < 0) != (value < 0)) return (mean - mean/n) + value/n;
  return mean + (value-mean)/n;
}

GAULFUNC int ga_fitness_history_record(ga_fitness_history *history, int success, double value)
{
  if (!history || !valid_direction(history->direction) || (success != 0 && success != 1))
    return 0;
  if (!success || !isfinite(value)) {
    if (history->failures == UINT64_MAX) return 0;
    ++history->failures;
    return 1;
  }
  if (history->samples == UINT64_MAX) return 0;
  if (!history->samples) {
    history->best = history->online = history->offline = value;
  } else {
    if (history->direction == GA_STATS_MINIMIZE ? value < history->best : value > history->best)
      history->best = value;
    history->online = update_mean(history->online, value, history->samples+1);
    history->offline = update_mean(history->offline, history->best, history->samples+1);
  }
  ++history->samples;
  return 1;
}

/**********************************************************************
  ga_fitness_mean()
  synopsis:     Determine mean of the fitness scores.
  parameters:	population *pop		The population to evaluate.
  		double *mean		Returns the mean fitness.
  return:	TRUE on success.
  last updated: 07 Jul 2004
 **********************************************************************/

GAULFUNC boolean ga_fitness_mean( population *pop, double *mean )
  {
  int           i;           /* Loop over all entities. */
  double        sum=0.0;     /* Sum of fitnesses. */

  if (!pop) die("Null pointer to population structure passed.");
  if (pop->size < 1) die("Pointer to empty population structure passed.");
  if (!mean) die("Null pointer to double passed.");

  for (i=0; i<pop->size; i++)
    {
    sum += pop->entity_iarray[i]->fitness;
    }

  *mean = sum / pop->size;

  return TRUE;
  }


/**********************************************************************
  ga_fitness_mean_stddev()
  synopsis:     Determine mean and standard deviation of the fitness
                scores.
  parameters:	population *pop		The population to evaluate.
  		double *mean		Returns the mean fitness.
		double *stddev		Returns the standard deviation of the fitnesses.
  return:	TRUE on success.
  last updated: 07 Jul 2004
 **********************************************************************/

GAULFUNC boolean ga_fitness_mean_stddev( population *pop,
                             double *mean, double *stddev )
  {
  int           i;                      /* Loop over all entities. */
  double        sum=0.0, sumsq=0.0;     /* Sum and sum squared. */
  double	deviation;		/* Distance to mean. */

  if (!pop) die("Null pointer to population structure passed.");
  if (pop->size < 1) die("Pointer to empty population structure passed.");
  if (!stddev || !mean) die("Null pointer to double passed.");

  for (i=0; i<pop->size; i++)
    {
    sum += pop->entity_iarray[i]->fitness;
    }

  *mean = sum / pop->size;

  for (i=0; i<pop->size; i++)
    {
    deviation = pop->entity_iarray[i]->fitness - *mean;
    sumsq += deviation*deviation;
    }

  *stddev = sqrt(sumsq/pop->size);

  return TRUE;
  }


/**********************************************************************
  ga_fitness_stats()
  synopsis:     Determine some stats about the fitness scores.
  parameters:	population *pop		The population to evaluate.
  		double *mean		Returns the average fitness.
  		double *median		Returns the median fitness.
		double *variance	Returns the variance of the fitnesses.
		double *stddev		Returns the standard deviation of the fitnesses.
		double *kurtosis	Returns the kurtosis of the fitnesses.
		double *skew		Returns the skew of the fitnesses.
  return:	TRUE on success.
  last updated: 17 Jul 2004
 **********************************************************************/

GAULFUNC boolean ga_fitness_stats( population *pop,
                          double *maximum, double *minimum,
                          double *mean, double *median,
                          double *variance, double *stddev,
                          double *kurtosis, double *skew )
  {
  int           i;                      /* Loop over all entities. */
  double	sum2=0.0,sum3=0.0,sum4=0.0;	/* Distribution moments (x pop->size). */
  double	tmp=0.0;		/* Used to save some lookups. */

  if (!pop) die("Null pointer to population structure passed.");
  if (pop->size < 1) die("Pointer to empty population structure passed.");
  if (!maximum || !minimum || !mean || !variance || !stddev || !kurtosis || !skew)
    die("Null pointer to double passed.");

  *minimum = pop->entity_iarray[0]->fitness;
  *maximum = pop->entity_iarray[pop->size-1]->fitness;
  *median = *minimum + (*maximum - *minimum)/2;

  for (i=0; i<pop->size; i++)
    {
    tmp += pop->entity_iarray[i]->fitness;
    }

  *mean = tmp / pop->size;

  for (i=0; i<pop->size; i++)
    {
    tmp = pop->entity_iarray[i]->fitness - *mean;
    sum2 += tmp*tmp;
    sum3 += tmp*tmp*tmp;	/* I hope my compiler optimises this... */
    sum4 += tmp*tmp*tmp*tmp;
    }

  *variance = sum2/pop->size;
  *skew = (sum3/pop->size)/pow(*variance,3.0/2.0);
  *kurtosis = (sum4/pop->size)/(*variance * *variance);
  *stddev = sqrt(*variance);

  return TRUE;
  }

