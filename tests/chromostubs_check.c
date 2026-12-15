#include "../examples/chromostubs.h"

int main(void)
{
  population pop = {0};
  entity src = {0}, dst = {0};
  gaulbyte *buffer = NULL;
  unsigned int capacity = 0;
  size_t size = 0;
  int i, j, ok;
  char *text;

  pop.num_chromosomes = 2;
  pop.len_chromosomes = 3;
  pop.chromosome_constructor = chromosome_XXX_allocate;
  pop.chromosome_destructor = chromosome_XXX_deallocate;
  pop.chromosome_replicate = chromosome_XXX_replicate;
  pop.chromosome_to_bytes = chromosome_XXX_to_bytes;
  pop.chromosome_from_bytes = chromosome_XXX_from_bytes;
  pop.chromosome_to_string = chromosome_XXX_to_string;
  pop.crossover = chromosome_XXX_crossover;
  pop.mutate = chromosome_XXX_mutate;
  pop.seed = chromosome_XXX_seed;
  pop.chromosome_constructor(&pop, &src);
  pop.chromosome_constructor(&pop, &dst);
  for (i = 0; i < 2; ++i)
    for (j = 0; j < 3; ++j)
      ((int *)src.chromosome[i])[j] = i * 3 + j - 2;

  ok = pop.chromosome_to_bytes(&pop, &src, &buffer, &capacity) == 6 * sizeof(int);
  pop.chromosome_from_bytes(&pop, &dst, buffer);
  text = pop.chromosome_to_string(&pop, &dst, NULL, &size);
  ok = ok && strcmp(text, "-2 -1 0 1 2 3") == 0;
  pop.chromosome_destructor(&pop, &src);
  pop.chromosome_destructor(&pop, &dst);
  s_free(buffer);
  s_free(text);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
