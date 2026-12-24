/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Evolve a variable-length word. Each node owns a separate letter. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef USE_OPENMP
#include <omp.h>
#endif

static const char target[] = "GAULGAUL";
enum { LIMIT = 12, SIZE = 48 };

static void *copy_letter(const void *src, void *userdata)
{
  char *letter = malloc(1);
  (void)userdata;
  if (letter) *letter = *(const char *)src;
  return letter;
}

static void release_letter(void *letter, void *userdata)
{
  (void)userdata;
  free(letter);
}

static void insert_letter(population *pop, entity *item, int index)
{
  char letter = target[random_int(4)];
  if (!ga_list_insert(pop, item, 0, index, &letter)) exit(EXIT_FAILURE);
}

static boolean score(population *pop, entity *item)
{
  const DLList *node = item->chromosome[0];
  int length = 0, matches = 0;
  (void)pop;
  for (; node; node = node->next, ++length)
    if (length < (int)sizeof(target)-1 && *(char *)node->data == target[length]) ++matches;
  item->fitness = matches - abs(length - ((int)sizeof(target)-1));
  return TRUE;
}

static void mutate(population *pop, entity *parent, entity *child)
{
  int n = dlink_size(parent->chromosome[0]);
  unsigned op = random_int(3);
  if (op == 0 && n > 1) {
    ga_mutate_list_swap(pop, parent, child);
    return;
  }
  ga_entity_copy_all_chromosomes(pop, child, parent);
  if (!n || (op == 1 && n < LIMIT))
    insert_letter(pop, child, random_int(n+1));
  else if (!ga_list_remove(pop, child, 0, random_int(n))) exit(EXIT_FAILURE);
}

static boolean report(int generation, population *pop)
{
  entity *best = ga_get_entity_from_rank(pop, 0);
  const DLList *node = best->chromosome[0];
  printf("generation=%d best=", generation);
  for (; node; node = node->next) putchar(*(char *)node->data);
  printf(" fitness=%.0f\n", best->fitness);
  return best->fitness < (double)strlen(target);
}

int main(void)
{
  ga_list_config config = {copy_letter, release_letter, NULL, NULL, NULL, 0, 0};
  population *pop;
  int i, j, solved;
#ifdef USE_OPENMP
  omp_set_num_threads(1);
#endif
  random_seed(185388);
  pop = ga_list_population_new(SIZE, 1, LIMIT, &config);
  if (!pop) return EXIT_FAILURE;
  pop->evaluate = score;
  pop->mutate = mutate;
  pop->select_one = ga_select_one_bestof2;
  pop->select_two = ga_select_two_bestof2;
  pop->generation_hook = report;
  ga_population_set_parameters(pop, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_SURVIVE,
                               0.8, 0.6, 0.0);
  for (i = 0; i < SIZE; ++i) {
    entity *item = ga_get_free_entity(pop);
    for (j = 0; j < i % (LIMIT+1); ++j) insert_letter(pop, item, j);
  }
  ga_evolution(pop, 200);
  solved = ga_get_entity_from_rank(pop, 0)->fitness == (double)strlen(target);
  ga_extinction(pop);
  return solved ? EXIT_SUCCESS : EXIT_FAILURE;
}
