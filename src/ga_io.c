/**********************************************************************
  ga_io.c
 **********************************************************************

  ga_io - Disk I/O routines.
  Copyright ©2003-2009, Stewart Adcock (http://saa.dyndns.org/)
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

  Synopsis:     Routines for reading/writing GA data from/onto disk.

  Both Windows and POSIX use the same binary stream format. The order and
  native widths of fields below are part of POPULATION 004 / ENTITY 001.
  Application-defined callbacks and user data must be restored by the caller.
 **********************************************************************/

#include "gaul/ga_core.h"
#include <limits.h>

#define POPULATION_TAG "FORMAT: GAUL POPULATION 004"
#define ENTITY_TAG     "FORMAT: GAUL ENTITY 001"

static boolean write_header(FILE *fp, const char *tag)
  {
  char info[64] = {0};
  snprintf(info, sizeof(info), "%s %s", GA_VERSION_STRING, GA_BUILD_DATE_STRING);
  return fwrite(tag, 1, strlen(tag), fp) == strlen(tag) &&
         fwrite(info, 1, sizeof(info), fp) == sizeof(info);
  }

static boolean read_header(FILE *fp, const char *tag)
  {
  char buffer[64];
  return fread(buffer, 1, strlen(tag), fp) == strlen(tag) &&
         memcmp(buffer, tag, strlen(tag)) == 0 &&
         fread(buffer, 1, sizeof(buffer), fp) == sizeof(buffer);
  }

static boolean read_footer(FILE *fp)
  {
  char footer[4];
  return fread(footer, 1, sizeof(footer), fp) == sizeof(footer) &&
         memcmp(footer, "END", sizeof(footer)) == 0 &&
         fgetc(fp) == EOF && !ferror(fp);
  }

static boolean finish_write(FILE *fp, boolean ok)
  {
  if (ok) ok = fwrite("END", 1, 4, fp) == 4;
  return fclose(fp) == 0 && ok;
  }

static boolean write_entity(FILE *fp, population *pop, entity *joe)
  {
  gaulbyte *buffer = NULL;
  unsigned int len, capacity = 0;
  boolean ok;

  len = pop->chromosome_to_bytes(pop, joe, &buffer, &capacity);
  ok = buffer && len && (!capacity || len <= capacity) &&
       fwrite(&joe->fitness, sizeof(double), 1, fp) == 1 &&
       fwrite(&len, sizeof(len), 1, fp) == 1 &&
       fwrite(buffer, 1, len, fp) == len;
  if (capacity && buffer) s_free(buffer);
  return ok;
  }

/* Check the available bytes before allocating space for a record. */
static long remaining_bytes(FILE *fp)
  {
  long start = ftell(fp), end;
  if (start < 0 || fseek(fp, 0, SEEK_END)) return -1;
  end = ftell(fp);
  if (end < start || fseek(fp, start, SEEK_SET)) return -1;
  return end - start;
  }

/* Built-in decoders copy a fixed number of bytes without a length argument.
 * Only accept a matching constructor, destructor and codec from a file. */
static unsigned int record_size(const population *pop, boolean from_file)
  {
  int n = pop->num_chromosomes, len = pop->len_chromosomes;
  size_t width;

  if (n <= 0 || len <= 0 || len > INT_MAX / n || n > INT_MAX / sizeof(void *))
    return 0;

#define MATCH_CODEC(kind) \
  (pop->chromosome_constructor == ga_chromosome_##kind##_allocate && \
   pop->chromosome_destructor == ga_chromosome_##kind##_deallocate && \
   (!from_file || !pop->chromosome_replicate || pop->chromosome_replicate == ga_chromosome_##kind##_replicate) && \
   (!from_file || !pop->chromosome_to_string || pop->chromosome_to_string == ga_chromosome_##kind##_to_string) && \
   pop->chromosome_to_bytes == ga_chromosome_##kind##_to_bytes && \
   pop->chromosome_from_bytes == ga_chromosome_##kind##_from_bytes)
  if (MATCH_CODEC(char)) width = len;
  else if (MATCH_CODEC(integer) && len <= INT_MAX / sizeof(int)) width = len * sizeof(int);
  else if (MATCH_CODEC(boolean) && len <= INT_MAX / sizeof(boolean)) width = len * sizeof(boolean);
  else if (MATCH_CODEC(double) && len <= INT_MAX / sizeof(double)) width = len * sizeof(double);
  else if (MATCH_CODEC(bitstring) && len <= INT_MAX - CHAR_BIT) width = ga_bit_sizeof(len);
  else return 0;
#undef MATCH_CODEC

  return width <= (size_t)INT_MAX / n ? (unsigned int)(width * n) : 0;
  }

static entity *read_entity(FILE *fp, population *pop, unsigned int expected)
  {
  unsigned int len;
  double fitness;
  gaulbyte *buffer;
  entity *joe = NULL;

  if (fread(&fitness, sizeof(fitness), 1, fp) != 1 ||
      fread(&len, sizeof(len), 1, fp) != 1 || !len || len != expected)
    return NULL;

  if (!(buffer = s_malloc(len))) return NULL;
  if (fread(buffer, 1, len, fp) == len)
    {
    joe = ga_get_free_entity(pop);
    joe->fitness = fitness;
    pop->chromosome_from_bytes(pop, joe, buffer);
    }
  s_free(buffer);
  return joe;
  }


enum GA_POPULATION_HOOK_OFFSET
  {
    GA_POPULATION_HOOK_OFFSET_GENERATION_HOOK,
    GA_POPULATION_HOOK_OFFSET_ITERATION_HOOK,
    GA_POPULATION_HOOK_OFFSET_DATA_DESTRUCTOR,
    GA_POPULATION_HOOK_OFFSET_DATA_REF_INCREMENTOR,
    GA_POPULATION_HOOK_OFFSET_POPULATION_DATA_DESTRUCTOR,
    GA_POPULATION_HOOK_OFFSET_POPULATION_DATA_COPY,
    GA_POPULATION_HOOK_OFFSET_CHROMOSOME_CONSTRUCTOR,
    GA_POPULATION_HOOK_OFFSET_CHROMOSOME_DESTRUCTOR,
    GA_POPULATION_HOOK_OFFSET_CHROMOSOME_REPLICATE,
    GA_POPULATION_HOOK_OFFSET_CHROMOSOME_TO_BYTES,
    GA_POPULATION_HOOK_OFFSET_CHROMOSOME_FROM_BYTES,
    GA_POPULATION_HOOK_OFFSET_CHROMOSOME_TO_STRING,
    GA_POPULATION_HOOK_OFFSET_EVALUATE,
    GA_POPULATION_HOOK_OFFSET_SEED,
    GA_POPULATION_HOOK_OFFSET_ADAPT,
    GA_POPULATION_HOOK_OFFSET_SELECT_ONE,
    GA_POPULATION_HOOK_OFFSET_SELECT_TWO,
    GA_POPULATION_HOOK_OFFSET_MUTATE,
    GA_POPULATION_HOOK_OFFSET_CROSSOVER,
    GA_POPULATION_HOOK_OFFSET_REPLACE,
    GA_POPULATION_HOOK_OFFSET_RANK,

    GA_POPULATION_HOOK_COUNT
  };

static boolean write_population(FILE *fp, population *pop)
  {
  int i, count = 0;
  int id[GA_POPULATION_HOOK_COUNT];
  int scheme = pop->scheme, elitism = pop->elitism;

  if (!write_header(fp, POPULATION_TAG) ||
      fwrite(&pop->size, sizeof(pop->size), 1, fp) != 1 ||
      fwrite(&pop->stable_size, sizeof(pop->stable_size), 1, fp) != 1 ||
      fwrite(&pop->num_chromosomes, sizeof(pop->num_chromosomes), 1, fp) != 1 ||
      fwrite(&pop->len_chromosomes, sizeof(pop->len_chromosomes), 1, fp) != 1 ||
      fwrite(&pop->crossover_ratio, sizeof(pop->crossover_ratio), 1, fp) != 1 ||
      fwrite(&pop->mutation_ratio, sizeof(pop->mutation_ratio), 1, fp) != 1 ||
      fwrite(&pop->migration_ratio, sizeof(pop->migration_ratio), 1, fp) != 1 ||
      fwrite(&pop->allele_mutation_prob, sizeof(pop->allele_mutation_prob), 1, fp) != 1 ||
      fwrite(&pop->allele_min_integer, sizeof(pop->allele_min_integer), 1, fp) != 1 ||
      fwrite(&pop->allele_max_integer, sizeof(pop->allele_max_integer), 1, fp) != 1 ||
      fwrite(&pop->allele_min_double, sizeof(pop->allele_min_double), 1, fp) != 1 ||
      fwrite(&pop->allele_max_double, sizeof(pop->allele_max_double), 1, fp) != 1 ||
      fwrite(&scheme, sizeof(scheme), 1, fp) != 1 ||
      fwrite(&elitism, sizeof(elitism), 1, fp) != 1 ||
      fwrite(&pop->island, sizeof(pop->island), 1, fp) != 1)
    return FALSE;

  /* -1 denotes an application callback, 0 denotes NULL. */
  id[GA_POPULATION_HOOK_OFFSET_GENERATION_HOOK] = ga_funclookup_ptr_to_id((void *)pop->generation_hook);
  id[GA_POPULATION_HOOK_OFFSET_ITERATION_HOOK]  = ga_funclookup_ptr_to_id((void *)pop->iteration_hook);

  /* GAUL doesn't define any functions for any of these four callbacks: */
  id[GA_POPULATION_HOOK_OFFSET_DATA_DESTRUCTOR]             = pop->data_destructor ? -1 : 0;
  id[GA_POPULATION_HOOK_OFFSET_DATA_REF_INCREMENTOR]        = pop->data_ref_incrementor ? -1 : 0;
  id[GA_POPULATION_HOOK_OFFSET_POPULATION_DATA_DESTRUCTOR]  = pop->population_data_destructor ? -1 : 0;
  id[GA_POPULATION_HOOK_OFFSET_POPULATION_DATA_COPY]        = pop->population_data_copy ? -1 : 0;

  id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_CONSTRUCTOR]  = ga_funclookup_ptr_to_id((void *)pop->chromosome_constructor);
  id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_DESTRUCTOR]   = ga_funclookup_ptr_to_id((void *)pop->chromosome_destructor);
  id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_REPLICATE]    = ga_funclookup_ptr_to_id((void *)pop->chromosome_replicate);
  id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_TO_BYTES]     = ga_funclookup_ptr_to_id((void *)pop->chromosome_to_bytes);
  id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_FROM_BYTES]   = ga_funclookup_ptr_to_id((void *)pop->chromosome_from_bytes);
  id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_TO_STRING]    = ga_funclookup_ptr_to_id((void *)pop->chromosome_to_string);

  id[GA_POPULATION_HOOK_OFFSET_EVALUATE]    = ga_funclookup_ptr_to_id((void *)pop->evaluate);
  id[GA_POPULATION_HOOK_OFFSET_SEED]        = ga_funclookup_ptr_to_id((void *)pop->seed);
  id[GA_POPULATION_HOOK_OFFSET_ADAPT]       = ga_funclookup_ptr_to_id((void *)pop->adapt);
  id[GA_POPULATION_HOOK_OFFSET_SELECT_ONE]  = ga_funclookup_ptr_to_id((void *)pop->select_one);
  id[GA_POPULATION_HOOK_OFFSET_SELECT_TWO]  = ga_funclookup_ptr_to_id((void *)pop->select_two);
  id[GA_POPULATION_HOOK_OFFSET_MUTATE]      = ga_funclookup_ptr_to_id((void *)pop->mutate);
  id[GA_POPULATION_HOOK_OFFSET_CROSSOVER]   = ga_funclookup_ptr_to_id((void *)pop->crossover);
  id[GA_POPULATION_HOOK_OFFSET_REPLACE]     = ga_funclookup_ptr_to_id((void *)pop->replace);
  id[GA_POPULATION_HOOK_OFFSET_RANK]        = ga_funclookup_ptr_to_id((void *)pop->rank);

/*
 * Warn user of any unhandled data.
 */
  for (i=0; i < GA_POPULATION_HOOK_COUNT; i++)
    if (id[i] == -1) count++;

  if (count>0)
    plog(LOG_NORMAL, "%d application hooks must be restored on load.", count);

  if (fwrite(id, sizeof(int), GA_POPULATION_HOOK_COUNT, fp) != GA_POPULATION_HOOK_COUNT)
    return FALSE;

  for (i=0; i<pop->size; i++)
    if (!write_entity(fp, pop, pop->entity_iarray[i])) return FALSE;
  return TRUE;
  }

GAULFUNC boolean ga_population_write(population *pop, char *fname)
  {
  FILE *fp;
  if (!pop || !fname || !record_size(pop, FALSE)) return FALSE;
  fp = fopen(fname, "wb");
  if (!fp) return FALSE;
  return finish_write(fp, write_population(fp, pop));
  }

/* Unknown application hooks (-1) and null hooks (0) both load as NULL.
 * Reject invalid indices and built-ins in slots of the wrong signature. */
static boolean valid_hooks(const int *id)
  {
  static const char *prefix[GA_POPULATION_HOOK_COUNT] = {
    NULL, NULL, NULL, NULL, NULL, NULL,
    "ga_chromosome_", "ga_chromosome_", "ga_chromosome_",
    "ga_chromosome_", "ga_chromosome_", "ga_chromosome_",
    NULL, "ga_seed_", NULL, "ga_select_one_", "ga_select_two_",
    "ga_mutate_", "ga_crossover_", "ga_replace_", "ga_rank_"
    };
  int i;
  for (i=0; i<GA_POPULATION_HOOK_COUNT; i++)
    {
    const char *label;
    if (id[i] < -1) return FALSE;
    if (id[i] <= 0) continue;
    label = ga_funclookup_id_to_label(id[i]);
    if (!label || !prefix[i] || strncmp(label, prefix[i], strlen(prefix[i])))
      return FALSE;
    }
  return TRUE;
  }

static boolean read_parameters(FILE *fp, population *pop)
  {
  int i, count = 0, scheme, elitism;
  int id[GA_POPULATION_HOOK_COUNT];
  if (fread(&pop->crossover_ratio, sizeof(pop->crossover_ratio), 1, fp) != 1 ||
      fread(&pop->mutation_ratio, sizeof(pop->mutation_ratio), 1, fp) != 1 ||
      fread(&pop->migration_ratio, sizeof(pop->migration_ratio), 1, fp) != 1 ||
      fread(&pop->allele_mutation_prob, sizeof(pop->allele_mutation_prob), 1, fp) != 1 ||
      fread(&pop->allele_min_integer, sizeof(pop->allele_min_integer), 1, fp) != 1 ||
      fread(&pop->allele_max_integer, sizeof(pop->allele_max_integer), 1, fp) != 1 ||
      fread(&pop->allele_min_double, sizeof(pop->allele_min_double), 1, fp) != 1 ||
      fread(&pop->allele_max_double, sizeof(pop->allele_max_double), 1, fp) != 1 ||
      fread(&scheme, sizeof(scheme), 1, fp) != 1 ||
      fread(&elitism, sizeof(elitism), 1, fp) != 1 ||
      fread(&pop->island, sizeof(pop->island), 1, fp) != 1 ||
      fread(id, sizeof(int), GA_POPULATION_HOOK_COUNT, fp) != GA_POPULATION_HOOK_COUNT ||
      !valid_hooks(id))
    return FALSE;
  pop->scheme = scheme;
  pop->elitism = elitism;
  pop->generation_hook        = (GAgeneration_hook)  ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_GENERATION_HOOK]);
  pop->iteration_hook         = (GAiteration_hook)   ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_ITERATION_HOOK]);

  pop->data_destructor        = (GAdata_destructor)      ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_DATA_DESTRUCTOR]);
  pop->data_ref_incrementor   = (GAdata_ref_incrementor) ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_DATA_REF_INCREMENTOR]);

  pop->population_data_destructor = (GAdata_destructor) ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_POPULATION_DATA_DESTRUCTOR]);
  pop->population_data_copy   = (GAdata_copy)           ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_POPULATION_DATA_COPY]);

  pop->chromosome_constructor = (GAchromosome_constructor) ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_CONSTRUCTOR]);
  pop->chromosome_destructor  = (GAchromosome_destructor)  ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_DESTRUCTOR]);
  pop->chromosome_replicate   = (GAchromosome_replicate)   ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_REPLICATE]);
  pop->chromosome_to_bytes    = (GAchromosome_to_bytes)    ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_TO_BYTES]);
  pop->chromosome_from_bytes  = (GAchromosome_from_bytes)  ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_FROM_BYTES]);
  pop->chromosome_to_string   = (GAchromosome_to_string)   ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_CHROMOSOME_TO_STRING]);

  pop->evaluate               = (GAevaluate)       ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_EVALUATE]);
  pop->seed                   = (GAseed)           ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_SEED]);
  pop->adapt                  = (GAadapt)          ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_ADAPT]);
  pop->select_one             = (GAselect_one)     ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_SELECT_ONE]);
  pop->select_two             = (GAselect_two)     ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_SELECT_TWO]);
  pop->mutate                 = (GAmutate)         ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_MUTATE]);
  pop->crossover              = (GAcrossover)      ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_CROSSOVER]);
  pop->replace                = (GAreplace)        ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_REPLACE]);
  pop->rank                   = (GArank)           ga_funclookup_id_to_ptr(id[GA_POPULATION_HOOK_OFFSET_RANK]);

/*
 * Warn user of any unhandled data.
 */
  for (i=0; i < GA_POPULATION_HOOK_COUNT; i++)
    if (id[i] == -1) count++;
  if (count) plog(LOG_NORMAL, "%d application hooks must be restored.", count);
  return TRUE;
  }

GAULFUNC population *ga_population_read(char *fname)
  {
  FILE *fp;
  population *pop = NULL;
  int size, stable, n, len, i;
  unsigned int bytes;
  size_t record;
  long remaining;
  boolean ok = FALSE;

  if (!fname || !(fp = fopen(fname, "rb"))) return NULL;
  if (!read_header(fp, POPULATION_TAG) ||
      fread(&size, sizeof(int), 1, fp) != 1 ||
      fread(&stable, sizeof(int), 1, fp) != 1 ||
      fread(&n, sizeof(int), 1, fp) != 1 ||
      fread(&len, sizeof(int), 1, fp) != 1 ||
      size < 0 || stable < 0 || stable >= INT_MAX / 4 ||
      n <= 0 || len <= 0 || len > INT_MAX / n)
    goto done;

  /* Do not reserve memory based on unverified file counts. The entity
   * arrays grow on demand, independently of the target population size. */
  pop = ga_population_new(0, n, len);
  if (!pop) goto done;
  pop->stable_size = stable;
  if (!read_parameters(fp, pop)) goto done;
  bytes = record_size(pop, TRUE);
  remaining = remaining_bytes(fp);
  record = sizeof(double) + sizeof(unsigned int) + bytes;
  if (!bytes || remaining < 4 || (remaining - 4) / record != (size_t)size ||
      (remaining - 4) % record != 0)
    goto done;
  for (i=0; i<size; i++)
    if (!read_entity(fp, pop, bytes)) goto done;
  ok = read_footer(fp);

done:
  if (fclose(fp) != 0) ok = FALSE;
  if (!ok && pop) ga_extinction(pop);
  return ok ? pop : NULL;
  }

GAULFUNC boolean ga_entity_write(population *pop, entity *joe, char *fname)
  {
  FILE *fp;
  if (!pop || !joe || !fname || !pop->chromosome_to_bytes ||
      pop->chromosome_to_bytes == ga_chromosome_list_to_bytes) return FALSE;
  fp = fopen(fname, "wb");
  if (!fp) return FALSE;
  return finish_write(fp, write_header(fp, ENTITY_TAG) && write_entity(fp, pop, joe));
  }

GAULFUNC entity *ga_entity_read(population *pop, char *fname)
  {
  FILE *fp;
  entity *joe = NULL;
  unsigned int bytes;
  long remaining;
  boolean ok = FALSE;

  if (!pop || !fname || !pop->chromosome_constructor ||
      !pop->chromosome_destructor || !pop->chromosome_from_bytes ||
      pop->chromosome_from_bytes == ga_chromosome_list_from_bytes ||
      !(fp = fopen(fname, "rb"))) return NULL;
  if (read_header(fp, ENTITY_TAG))
    {
    remaining = remaining_bytes(fp);
    bytes = record_size(pop, FALSE);
    /* Standalone entities may use an application-supplied decoder. */
    if (!bytes && ga_funclookup_ptr_to_id((void *)pop->chromosome_from_bytes) == -1 &&
        remaining > (long)(sizeof(double) + sizeof(unsigned int) + 4) &&
        remaining - sizeof(double) - sizeof(unsigned int) - 4 <= UINT_MAX)
      bytes = (unsigned int)(remaining - sizeof(double) - sizeof(unsigned int) - 4);
    if (bytes && remaining >= 0 && remaining == sizeof(double) + sizeof(unsigned int) + bytes + 4)
      joe = read_entity(fp, pop, bytes);
    ok = joe && read_footer(fp);
    }
  if (fclose(fp) != 0) ok = FALSE;
  if (!ok && joe) ga_entity_dereference(pop, joe);
  return ok ? joe : NULL;
  }
