/**********************************************************************
  test_simplex.c
 **********************************************************************

  test_simplex - Test program for GAUL.
  Copyright ©2002-2006, Stewart Adcock <stewart@linux-domain.com>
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

  Synopsis:	Test program for GAUL's simplex algorithm.

		This program aims to solve a function of the form
		(0.75-A)+(0.95-B)^2+(0.23-C)^3+(0.71-D)^4 = 0

 **********************************************************************/

#include "gaul.h"

/**********************************************************************
  test_to_double()
  synopsis:     Convert to double array.
  parameters:
  return:
  last updated: 25 Nov 2002
 **********************************************************************/

static boolean test_to_double(population *pop, entity *this_entity, double *array)
  {

  if (!pop) die("Null pointer to population structure passed.");
  if (!this_entity) die("Null pointer to entity structure passed.");

  array[0] = ((double *)this_entity->chromosome[0])[0];
  array[1] = ((double *)this_entity->chromosome[0])[1];
  array[2] = ((double *)this_entity->chromosome[0])[2];
  array[3] = ((double *)this_entity->chromosome[0])[3];

  return TRUE;
  }


/**********************************************************************
  test_from_double()
  synopsis:     Convert from double array.
  parameters:
  return:
  last updated: 25 Nov 2002
 **********************************************************************/

static boolean test_from_double(population *pop, entity *this_entity, double *array)
  {

  if (!pop) die("Null pointer to population structure passed.");
  if (!this_entity) die("Null pointer to entity structure passed.");

  if (!this_entity->chromosome) die("Entity has no chromsomes.");

  ((double *)this_entity->chromosome[0])[0] = array[0];
  ((double *)this_entity->chromosome[0])[1] = array[1];
  ((double *)this_entity->chromosome[0])[2] = array[2];
  ((double *)this_entity->chromosome[0])[3] = array[3];

  return TRUE;
  }


#include "simplex_case.h"

int main(void)
  {
  return run_simplex(ga_simplex, test_to_double, test_from_double);
  }
