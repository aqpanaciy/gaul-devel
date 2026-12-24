/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef USE_OPENMP
#include <omp.h>
#endif

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "Convergence line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

static void check_count(ga_match_stats s, uint64_t matches, uint64_t total)
{
  CHECK(s.matches == matches && s.comparisons == total);
  if (total) CHECK(s.fraction == (double)matches/total);
  else CHECK(isnan(s.fraction));
}

static int parity(const void *a, const void *b, int k, void *data)
{
  int *calls = data;
  if (*calls < 0) return -1;
  ++*calls;
  return (((const int *)a)[k] & 1) == (((const int *)b)[k] & 1);
}

static void mixed(void)
{
  population pop = {0};
  entity items[3] = {0};
  entity *order[] = {items, items+1, items+2};
  int a[] = {1, 2}, b[] = {1, 3}, calls = 0;
  char letter = 'A';
  boolean yes = TRUE, no = FALSE;
  gaulbyte bits = 0, padded = 0;
  void *first[] = {a, &letter, &yes, &bits, a};
  void *second[] = {a, &letter, &yes, &padded, a};
  void *third[] = {b, &letter, &no, &bits, b};
  ga_convergence_rule rules[] = {
    {GA_ALLELE_INTEGER, 2, 0, 0, NULL, NULL},
    {GA_ALLELE_CHAR, 1, 0, 0, NULL, NULL},
    {GA_ALLELE_BOOLEAN, 1, 0, 0, NULL, NULL},
    {GA_ALLELE_BIT, 3, 0, 0, NULL, NULL},
    {GA_ALLELE_CUSTOM, 2, 0, 0, parity, &calls}
  };
  ga_convergence s;
  pop.num_chromosomes = 5;
  pop.len_chromosomes = 3;
  pop.max_size = 3;
  pop.entity_iarray = order;
  items[0].chromosome = first;
  items[1].chromosome = second;
  items[2].chromosome = third;
  ga_bit_set(&padded, 3);
  for (pop.size = 0; pop.size < 2; ++pop.size) {
    CHECK(ga_population_convergence(&pop, rules, 5, &s));
    check_count(s.genotypes, 0, 0);
    check_count(s.chromosomes, 0, 0);
    check_count(s.alleles, 0, 0);
  }
  CHECK(calls == 0);
  CHECK(ga_population_convergence(&pop, rules, 5, &s));
  check_count(s.genotypes, 1, 1);
  check_count(s.chromosomes, 5, 5);
  check_count(s.alleles, 9, 9);
  pop.size = 3;
  calls = 0;
  CHECK(ga_population_convergence(&pop, rules, 5, &s));
  CHECK(calls == 6);
  check_count(s.genotypes, 1, 3);
  check_count(s.chromosomes, 9, 15);
  check_count(s.alleles, 21, 27);
  CHECK(!ga_population_convergence(NULL, rules, 5, &s));
  CHECK(!ga_population_convergence(&pop, NULL, 5, &s));
  CHECK(!ga_population_convergence(&pop, rules, 5, NULL));
  CHECK(!ga_population_convergence(&pop, rules, 4, &s));
  rules[0].length = 0;
  CHECK(!ga_population_convergence(&pop, rules, 5, &s));
  rules[0].length = 4;
  CHECK(!ga_population_convergence(&pop, rules, 5, &s));
  rules[0].length = 2;
  rules[4].equal = NULL;
  CHECK(!ga_population_convergence(&pop, rules, 5, &s));
  rules[4].equal = parity;
  third[1] = NULL;
  CHECK(!ga_population_convergence(&pop, rules, 5, &s) && calls == 6);
  third[1] = &letter;
  calls = -1;
  CHECK(!ga_population_convergence(&pop, rules, 5, &s));
  pop.size = pop.max_size = INT_MAX;
  CHECK(!ga_population_convergence(&pop, rules, 5, &s));
  check_count(s.genotypes, 1, 3);
  check_count(s.chromosomes, 9, 15);
  check_count(s.alleles, 21, 27);
}

static void real_values(void)
{
  double left[] = {0, 1, 128, -0.25, INFINITY, NAN, -DBL_MAX, -INFINITY};
  double right[] = {-0.0, 1.5, 129, 0.25, INFINITY, NAN, DBL_MAX, INFINITY};
  ga_convergence_rule rule = {GA_ALLELE_DOUBLE, 8, 0, 0, NULL, NULL};
  ga_convergence s;
  population *pop = ga_genesis_double(2, 1, 8, NULL, NULL, NULL, NULL, NULL,
                                      NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
  memcpy(ga_get_free_entity(pop)->chromosome[0], left, sizeof left);
  memcpy(ga_get_free_entity(pop)->chromosome[0], right, sizeof right);
  CHECK(ga_population_convergence(pop, &rule, 1, &s));
  check_count(s.alleles, 2, 8);
  rule.abs_tol = 0.5;
  rule.rel_tol = 0.01;
  CHECK(ga_population_convergence(pop, &rule, 1, &s));
  check_count(s.alleles, 5, 8);
  check_count(s.genotypes, 0, 1);
  rule.abs_tol = DBL_MAX;
  rule.rel_tol = 1;
  CHECK(ga_population_convergence(pop, &rule, 1, &s));
  check_count(s.alleles, 5, 8);
  rule.abs_tol = NAN;
  CHECK(!ga_population_convergence(pop, &rule, 1, &s));
  rule.abs_tol = 0;
  rule.rel_tol = -1;
  CHECK(!ga_population_convergence(pop, &rule, 1, &s));
  rule.rel_tol = 2;
  CHECK(!ga_population_convergence(pop, &rule, 1, &s));
  rule.rel_tol = 0;
  rule.kind = GA_ALLELE_INTEGER;
  CHECK(!ga_population_convergence(pop, &rule, 1, &s));
  ga_extinction(pop);
}

typedef struct {
  int observe, stop, events;
  unsigned trace[512];
  unsigned next;
} run_data;

static void record_event(run_data *run, unsigned value)
{
  CHECK(run->events < 512);
  run->trace[run->events++] = value;
}

static boolean score(population *pop, entity *item)
{
  record_event(ga_population_get_data(pop), ga_bit_decode_binary_uint(item->chromosome[0], 0, 8));
  item->fitness = 1; /* Different genotypes deliberately have equal fitness. */
  return TRUE;
}

static boolean generation(int g, population *pop)
{
  run_data *run = ga_population_get_data(pop);
  ga_convergence_rule rule = {GA_ALLELE_BIT, 8, 0, 0, NULL, NULL};
  ga_convergence s;
  int i;
  record_event(run, 256+g);
  if (run->observe) {
    CHECK(ga_population_convergence(pop, &rule, 1, &s));
    if (run->stop && s.genotypes.comparisons &&
        s.genotypes.matches == s.genotypes.comparisons) return FALSE;
    if (!g) CHECK(s.genotypes.matches < s.genotypes.comparisons);
  }
  for (i = 0; i < pop->size; ++i) {
    entity *item = pop->entity_iarray[i];
    CHECK(item->fitness == 1);
    record_event(run, 512+ga_bit_decode_binary_uint(item->chromosome[0], 0, 8));
  }
  return TRUE;
}

static void evolve(run_data *run)
{
  population *pop;
  random_seed(862);
  pop = ga_genesis_bitstring(12, 1, 8, generation, NULL, NULL, NULL, score,
                            run->stop ? ga_seed_bitstring_zero : ga_seed_bitstring_random,
                            NULL, ga_select_one_bestof2, ga_select_two_bestof2,
                            ga_mutate_bitstring_singlepoint, ga_crossover_bitstring_doublepoints,
                            NULL, run);
  ga_population_set_parameters(pop, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_SURVIVE, 0.9, 0.1, 0);
  CHECK(ga_evolution(pop, 5) == (run->stop ? 0 : 5));
  ga_extinction(pop);
  run->next = random_rand();
}

/* Optional CPU time probe. Keep timing thresholds out of CTest. */
static void timing(int n)
{
  ga_convergence_rule rule = {GA_ALLELE_INTEGER, 32, 0, 0, NULL, NULL};
  ga_convergence s;
  population *pop = ga_genesis_integer(n, 1, 32, NULL, NULL, NULL, NULL, NULL,
                                      ga_seed_integer_zero, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
  int i;
  while (pop->size < n) CHECK(ga_seed_integer_zero(pop, ga_get_free_entity(pop)));
  for (i = 0; i < 5; ++i) {
    clock_t start = clock();
    CHECK(ga_population_convergence(pop, &rule, 1, &s));
    printf("%d %llu %.6f\n", n, (unsigned long long)s.alleles.comparisons,
           (double)(clock()-start)/CLOCKS_PER_SEC);
    CHECK(s.genotypes.matches == (uint64_t)n*(n-1)/2);
  }
  ga_extinction(pop);
}

int main(int argc, char **argv)
{
  run_data plain = {0}, observed = {0}, stopped = {0};
#ifdef USE_OPENMP
  /* The paired trace records the serial order of evaluation callbacks. */
  omp_set_num_threads(1);
#endif
  mixed();
  real_values();
  observed.observe = stopped.observe = stopped.stop = 1;
  evolve(&plain);
  evolve(&observed);
  CHECK(plain.events == observed.events && plain.next == observed.next);
  CHECK(memcmp(plain.trace, observed.trace, sizeof plain.trace) == 0);
  evolve(&stopped);
  if (argc == 2 && !strcmp(argv[1], "--timing")) {
    timing(250);
    timing(500);
    timing(1000);
  }
  return 0;
}
