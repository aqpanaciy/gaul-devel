/**********************************************************************
  ga_replace.c
 **********************************************************************

  ga_replace - Genetic algorithm replacement operators.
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

  Synopsis:     Routines for performing GA replacement operations.

		These functions should duplicate user data where
		appropriate.

  To do:	Replace parents if less fit.
		Replace most similar entities.
		Replace 'oldest' entities.

 **********************************************************************/

#include "gaul/ga_core.h"
#include <math.h>

/* Earlier replacements may have shifted the unprocessed children. */
static int pending_rank(population *pop, entity *child)
  {
  int i;
  for (i=pop->size-1; i>=pop->orig_size; --i)
    if (pop->entity_iarray[i] == child) return i;
  die("Dodgy replacement requested.");
  return -1;
  }

/**********************************************************************
  ga_replace_by_fitness()
  synopsis:	Replace by fitness.  (i.e. New entity gets inserted
		into population, according to fitness, and least fit
		entity dies.)
  parameters:
  return:
  last updated: 11 Apr 2002
 **********************************************************************/

GAULFUNC void ga_replace_by_fitness(population *pop, entity *child)
  {
  int		i, j;		/* Loop over entities. */
  entity	*tmp;		/* For swapping. */

  i = pending_rank(pop, child);

  if (pop->orig_size > 0 && child->fitness > GA_MIN_FITNESS &&
      child->fitness >= pop->entity_iarray[pop->orig_size-1]->fitness)
    {
    tmp = pop->entity_iarray[pop->orig_size-1];
    pop->entity_iarray[pop->orig_size-1] = pop->entity_iarray[i];
    pop->entity_iarray[i] = tmp;

    /* Shuffle entity to rightful location. */
    j = pop->orig_size-1;
    while (j>0 && pop->entity_iarray[j]->fitness > pop->entity_iarray[j-1]->fitness)
      {
      tmp = pop->entity_iarray[j];
      pop->entity_iarray[j] = pop->entity_iarray[j-1];
      pop->entity_iarray[j-1] = tmp;
      j--;
      }
    }

  /* The child's original slot holds either the rejected child or the
   * displaced parent. Only the parent prefix was reordered above. */
  ga_entity_dereference_by_rank(pop, i);

  return;
  }

/* Keep the resident prefix ranked and the pending suffix in arrival order.
 * The vacated child slot owns the victim until normal GAUL teardown. */
static void replace_resident(population *pop, entity *child, boolean choose_random)
  {
  int slot = pending_rank(pop, child);
  int last = pop->orig_size - 1;
  entity **order = pop->entity_iarray;

  if (last >= 0 && isfinite(child->fitness) && child->fitness > GA_MIN_FITNESS)
    {
    int i = choose_random ? (int)random_int(pop->orig_size) : last;
    order[slot] = order[i];
    for (; i < last; ++i) order[i] = order[i+1];
    order[last] = child;

    /* Only a strict preference moves the child ahead of a survivor. */
    while (i > 0 && pop->rank(pop, child, pop, order[i-1]) > 0)
      {
      order[i] = order[i-1];
      order[--i] = child;
      }
    }
  ga_entity_dereference_by_rank(pop, slot);
  }

GAULFUNC void ga_replace_worst(population *pop, entity *child)
  {
  replace_resident(pop, child, FALSE);
  }

GAULFUNC void ga_replace_random(population *pop, entity *child)
  {
  replace_resident(pop, child, TRUE);
  }


