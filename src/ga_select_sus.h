/* SPDX-License-Identifier: GPL-2.0-or-later
 * Stochastic universal sampling from ga_select.c.
 * Copyright (C) 2000-2009 Stewart Adcock.
 * Private to GAUL and the historical S-Lang replay test.
 */
#ifndef GAUL_SELECT_SUS_INTERNAL_H
#define GAUL_SELECT_SUS_INTERNAL_H

#include "gaul/ga_core.h"

/* Keep the minimum selection count of one without relying on a max macro. */
static int gaul_sus_count(int size, double ratio)
  {
  int count = (int)floor(size * ratio);
  return count < 1 ? 1 : count;
  }

/**********************************************************************
  gaul_select_sum_fitness()
  synopsis:	Determine sum of entity fitnesses.
  parameters:	population *pop
  return:	double sum
  last updated: 11 Jun 2002
 **********************************************************************/

static double gaul_select_sum_fitness( population *pop )
  {
  int           i;		/* Loop over all entities. */
  double        sum=0.0;	/* Sum and sum squared. */

  for (i=0; i<pop->orig_size; i++)
    {
    sum += pop->entity_iarray[i]->fitness;
    }

  return sum;
  }

static boolean gaul_select_two_sus_with_shuffle(population *pop, entity **mother,
                                                entity **father,
                                                void (*shuffle)(int, int *, int *))
  {
  double	sum;			/* Fitness total. */
  int		*ordered;		/* Ordered indices. */
  int		i;			/* Loop variable over indices. */

  if (!pop) die("Null pointer to population structure passed.");

  *mother = NULL;

  if (pop->orig_size < 1)
    {
    return TRUE;
    }

  if (pop->select_state == 0)
    { /* First call of this generation. */
    pop->selectdata.num_to_select = gaul_sus_count(pop->orig_size, pop->crossover_ratio);
    sum = gaul_select_sum_fitness(pop);
    pop->selectdata.step = sum/pop->selectdata.num_to_select;
    pop->selectdata.offset1 = pop->selectdata.offset2 = random_double(pop->selectdata.step);
    pop->selectdata.current1=0;
    pop->selectdata.current2=0;
    pop->selectdata.permutation=NULL;

    if ( !(pop->selectdata.permutation = s_malloc(sizeof(int)*pop->orig_size)) )
      die("Unable to allocate memory");
    if ( !(ordered = s_malloc(sizeof(int)*pop->orig_size)) )
      die("Unable to allocate memory");
    for (i=0; i<pop->orig_size;i++)
      ordered[i]=i;
    shuffle(pop->orig_size, ordered, pop->selectdata.permutation);
    s_free(ordered);
    }
  else if (pop->select_state > pop->selectdata.num_to_select)
    {
    s_free(pop->selectdata.permutation);
    pop->selectdata.permutation=NULL;
    return TRUE;
    }
  else
    {
    pop->selectdata.offset1 += pop->selectdata.step;
    pop->selectdata.offset2 += pop->selectdata.step;
    }

  while (pop->selectdata.offset1 > pop->entity_iarray[pop->selectdata.current1]->fitness)
    {
    pop->selectdata.offset1 -= pop->entity_iarray[pop->selectdata.current1]->fitness;
    pop->selectdata.current1++;
    if (pop->selectdata.current1>=pop->orig_size) pop->selectdata.current1-=pop->orig_size;
    }

  while (pop->selectdata.offset2 > pop->entity_iarray[pop->selectdata.permutation[pop->selectdata.current2]]->fitness)
    {
    pop->selectdata.offset2 -= pop->entity_iarray[pop->selectdata.permutation[pop->selectdata.current2]]->fitness;
    pop->selectdata.current2++;
    if (pop->selectdata.current2>=pop->orig_size) pop->selectdata.current2-=pop->orig_size;
    }

  *mother = pop->entity_iarray[pop->selectdata.current1];
  *father = pop->entity_iarray[pop->selectdata.permutation[pop->selectdata.current2]];

  pop->select_state++;

  return FALSE;
  }

#endif
