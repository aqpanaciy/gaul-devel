/* External observation of the complete rank array, including the discarded tail. */
#include <gaul.h>
#include <stdio.h>
#include <stdint.h>

static unsigned long calls;
static int compare(population *pa, entity *a, population *pb, entity *b)
{
  (void)pa;
  (void)pb;
  ++calls;
  return (a->fitness > b->fitness) - (a->fitness < b->fitness);
}

static void sample(int n, int keep, int levels, int custom)
{
  static entity members[10000];
  static entity *order[10000];
  population pop = {0};
  uint32_t state = 12345678;
  int i, distinct = 0, seen[65] = {0};
  pop.size = n;
  pop.stable_size = keep;
  pop.entity_iarray = order;
  pop.rank = custom ? compare : ga_rank_fitness;
  for (i = 0; i < n; ++i) {
    int score;
    state = state * 1664525u + 1013904223u;
    score = levels ? (int)((state >> 16) % levels) : i;
    if (!levels || !seen[score]++) ++distinct;
    members[i].fitness = score;
    order[i] = &members[i];
  }
  calls = 0;
  ga_population_sort(&pop);
  printf("%s %d %d %d %d %lu", custom ? "custom" : "default",
         n, keep, levels, n - distinct, calls);
  for (i = 0; i < n; ++i) printf(" %d", (int)(order[i] - members));
  putchar('\n');
}

int main(void)
{
  int custom;
  for (custom = 0; custom <= 1; ++custom) {
    sample(16, 16, 0, custom);
    sample(16, 4, 0, custom);
    sample(16, 16, 1, custom);
    sample(16, 16, 4, custom);
    sample(16, 4, 4, custom);
    sample(1000, 1000, 65, custom);
    sample(10000, 10000, 65, custom);
  }
  return 0;
}
