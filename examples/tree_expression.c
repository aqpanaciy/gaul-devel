/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Fit x*x+x on seven integer samples using ordered expression trees. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef USE_OPENMP
#include <omp.h>
#endif

enum { SIZE = 48, LIMIT = 15 };

static void *copy_symbol(const void *src, void *data)
{
  char *symbol = malloc(1);
  (void)data;
  if (symbol) *symbol = *(const char *)src;
  return symbol;
}

static void release_symbol(void *value, void *data)
{
  (void)data;
  free(value);
}

/* Generate one leaf or a single operation. Evolution builds deeper trees. */
static const ga_tree_node *generate(int c, int nodes, int depth, int *count, void *data)
{
  ga_tree_node *out = data;
  int i;
  (void)c;
  *count = depth && nodes >= 3 && random_int(2) ? 3 : 1;
  for (i = 0; i < *count; ++i) {
    out[i].left = out[i].right = -1;
    out[i].value = &"x1"[random_int(2)];
  }
  if (*count == 3) {
    out[0].value = &"+-*"[random_int(3)];
    out[0].left = 1;
    out[0].right = 2;
  }
  return out;
}

static int evaluate(const ga_tree_node *nodes, int i, int x)
{
  char op = *(const char *)nodes[i].value;
  int a, b;
  if (op == 'x') return x;
  if (op == '1') return 1;
  a = evaluate(nodes, nodes[i].left, x);
  b = evaluate(nodes, nodes[i].right, x);
  return op == '+' ? a+b : op == '-' ? a-b : a*b;
}

static boolean score(population *pop, entity *item)
{
  const ga_tree_node *nodes = ga_tree_nodes(pop, item, 0, NULL);
  int x, error = 0;
  if (!nodes) return FALSE;
  for (x = -3; x <= 3; ++x) error += abs(evaluate(nodes, 0, x) - (x*x+x));
  item->fitness = -error;
  return TRUE;
}

static boolean report(int generation, population *pop)
{
  entity *best = ga_get_entity_from_rank(pop, 0);
  int i, n;
  const ga_tree_node *nodes = ga_tree_nodes(pop, best, 0, &n);
  printf("generation=%d expression=", generation);
  for (i = 0; i < n; ++i) putchar(*(const char *)nodes[i].value);
  printf(" error=%d\n", -(int)best->fitness);
  return best->fitness < 0;
}

int main(void)
{
  ga_tree_node scratch[3];
  ga_tree_limit limit = {LIMIT, 4};
  ga_tree_config cfg = {{copy_symbol, release_symbol, NULL, NULL, scratch, 0, 0}, &limit, generate};
  population *pop;
  int i, solved;
#ifdef USE_OPENMP
  omp_set_num_threads(1);
#endif
  random_seed(185389);
  pop = ga_tree_population_new(SIZE, 1, &cfg);
  if (!pop) return EXIT_FAILURE;
  pop->evaluate = score;
  pop->select_one = ga_select_one_bestof2;
  pop->select_two = ga_select_two_bestof2;
  pop->generation_hook = report;
  ga_population_set_parameters(pop, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_SURVIVE,
                               0.8, 0.6, 0.0);
  for (i = 0; i < SIZE; ++i) {
    if (!ga_seed_tree(pop, ga_get_free_entity(pop))) {
      ga_extinction(pop);
      return EXIT_FAILURE;
    }
  }
  ga_evolution(pop, 200);
  solved = ga_get_entity_from_rank(pop, 0)->fitness == 0;
  ga_extinction(pop);
  return solved ? EXIT_SUCCESS : EXIT_FAILURE;
}
