/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Private trial worker. The public CLI validates the matrix and owns the files. */
#include <gaul.h>
#include "../binary/tasks.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "real.h"

enum { SIZE = 100, MAX_BITS = 256 };
typedef struct {
  binary_task task;
  ga_mt19937 *rng;
  unsigned budget, calls, hit;
  int partial, stop_on_hit, peak_size;
  double best;
  char genome[MAX_BITS + 1];
  const char *failure;
} trial;

static trial *context(population *pop)
{
  return (trial *)ga_population_get_data(pop);
}

#include "mt_operators.h"

static int stopped(const trial *t)
{
  return t->failure || t->calls >= t->budget || (t->stop_on_hit && t->hit);
}

static void bits(entity *item, int n, char *out)
{
  int i;
  for (i = 0; i < n; ++i) out[i] = ga_bit_get(item->chromosome[0], i) ? '1' : '0';
  out[n] = 0;
}

static boolean objective_score(population *pop, entity *item)
{
  char genome[MAX_BITS + 1];
#ifdef GAUL_BENCH_TEST
  const char *fault = getenv("BENCH_FAULT");
  if (fault && context(pop)->calls == 3) {
    if (!strcmp(fault, "callback")) return FALSE;
    if (!strcmp(fault, "nonfinite")) {
      item->fitness = NAN;
      return TRUE;
    }
  }
#endif
  bits(item, pop->len_chromosomes, genome);
  item->fitness = binary_score(context(pop)->task, genome, pop->len_chromosomes);
  return item->fitness >= 0;
}

static void record(trial *t, const char *event, int generation)
{
  printf("event %s %u %d %.17g %s\n", event, t->calls, generation, t->best, t->genome);
}

/* GAUL visits every slot in a batch. Close the gate before calling the
 * objective and suppress the generation hook for an incomplete batch. */
static boolean evaluate(population *pop, entity *item, GAevaluate objective)
{
  trial *t = context(pop);
  int n = pop->len_chromosomes;
  if (stopped(t)) {
    t->partial = 1;
    return FALSE;
  }
  if (pop->size > t->peak_size) t->peak_size = pop->size;
  if (pop->size > 10000 || (t->calls % 100 == 0 && peak_bytes() > 1073741824.0)) {
    t->failure = "resource";
    return FALSE;
  }
  ++t->calls;
  if (!objective(pop, item)) t->failure = "callback";
  else if (!isfinite(item->fitness)) t->failure = "nonfinite";
  else if (item->fitness < 0 || item->fitness > n) t->failure = "invalid";
  if (t->failure) return FALSE;
  if (item->fitness == n && !t->hit) t->hit = t->calls;
  if (t->calls == 1 || item->fitness > t->best) {
    t->best = item->fitness;
    bits(item, n, t->genome);
    record(t, "improvement", pop->generation);
  }
  if (t->calls == 1 || t->calls == 100 || t->calls == 1000 ||
      t->calls == 10000 || t->calls == t->budget)
    record(t, "checkpoint", pop->generation);
  return TRUE;
}

static boolean score(population *pop, entity *item)
{
#ifdef GAUL_BENCH_TEST
  if (getenv("BENCH_RESCORE") && !evaluate(pop, item, objective_score)) return FALSE;
#endif
  return evaluate(pop, item, objective_score);
}

static void snapshot(population *pop, const char *label)
{
  int i;
  char genome[MAX_BITS + 1];
  printf("population %s %u", label, context(pop)->calls);
  for (i = 0; i < pop->size; ++i) {
    bits(pop->entity_iarray[i], pop->len_chromosomes, genome);
    printf(" %s", genome);
  }
  putchar('\n');
}

static boolean generation(int g, population *pop)
{
  trial *t = context(pop);
  if (t->partial || t->failure) return FALSE;
#ifdef GAUL_BENCH_TEST
  if (getenv("BENCH_CHAMPIONS")) {
    char genome[MAX_BITS + 1];
    entity *champion = ga_get_entity_from_rank(pop, 0);
    bits(champion, pop->len_chromosomes, genome);
    printf("champion %d %.0f %s\n", g, champion->fitness, genome);
  }
#endif
  record(t, "generation", g);
  if (!g) snapshot(pop, "initial");
  return !stopped(t);
}

static void stream(trial *t)
{
  size_t i, n;
  unsigned char *data;
  if (t->rng) {
    n = ga_mt19937_state_size();
    data = malloc(n);
    if (!data || !ga_mt19937_export(t->rng, data, n)) exit(EXIT_FAILURE);
  } else {
    n = random_get_state_str_len();
    data = (unsigned char *)random_get_state_str();
  }
  printf("stream %u ", t->calls);
  for (i = 0; i < n; ++i) printf("%02x", data[i]);
  putchar('\n');
  if (t->rng) free(data);
}

void builtin_snapshot(unsigned calls)
{
  trial t = {0};
  t.calls = calls;
  stream(&t);
}

static unsigned number(const char *arg)
{
  char *end;
  unsigned long long value = strtoull(arg, &end, 10);
  if (!*arg || *end || strspn(arg, "0123456789") != strlen(arg) || value > UINT32_MAX)
    exit(EXIT_FAILURE);
  return (unsigned)value;
}

static double parameter(const char *arg, double maximum)
{
  char *end;
  double value = strtod(arg, &end);
  if (end == arg || *end || !isfinite(value) || value < 0 || value > maximum)
    exit(EXIT_FAILURE);
  return value;
}

int main(int argc, char **argv)
{
  trial t = {0};
  population *pop;
  int n, mt, single, multi, elite;
  unsigned seed;
#ifdef GAUL_BENCH_TEST
  random_state before, after;
#endif
  if (argc != 10 && argc != 8) return EXIT_FAILURE;
  n = (int)number(argv[1]);
  t.budget = number(argv[2]);
  seed = number(argv[3]);
  mt = !strcmp(argv[4], "mt19937");
  t.stop_on_hit = !strcmp(argv[5], "target");
  if (argc == 10 && !strcmp(argv[4], "builtin") &&
      (!strcmp(argv[5], "scale_scan") || !strcmp(argv[5], "scale_heap"))) {
    unsigned size = number(argv[8]), cost = number(argv[9]);
    if (!size) return EXIT_FAILURE;
    return real_trial(argv[6], argv[7], n, t.budget, seed, 0, 0, 0,
                      !strcmp(argv[5], "scale_heap") ? 2 : 1, size, cost);
  }
  if (argc == 8 || !strcmp(argv[7], "de")) {
    double weight = 0.8, cr = 0.9;
    if (argc == 10) {
      weight = parameter(argv[8], 2.0);
      cr = parameter(argv[9], 1.0);
    }
    int timing = !strcmp(argv[5], "clock_scan") ? 1 : !strcmp(argv[5], "clock_heap") ? 2 : 0;
    if (strcmp(argv[4], "builtin") || (!timing && !t.stop_on_hit && strcmp(argv[5], "fixed")) ||
        (timing && argc != 8))
      return EXIT_FAILURE;
    return real_trial(argv[6], argv[7], n, t.budget, seed, t.stop_on_hit, weight, cr, timing, 0, 0);
  }
  t.task = binary_lookup(argv[6]);
  single = !strcmp(argv[7], "singlepoints");
  multi = !strcmp(argv[8], "multipoint");
  elite = !strcmp(argv[9], "one_parent_survives");
  if (!binary_dimension(t.task, n) || (mt && t.task != ONEMAX) ||
      ((single || multi || elite) && t.task != TRAP5) ||
      (!single && strcmp(argv[7], "doublepoints")) ||
      (!multi && strcmp(argv[8], "singlepoint")) ||
      (!elite && strcmp(argv[9], "parents_die")) ||
      (!mt && strcmp(argv[4], "builtin")) ||
      (!t.stop_on_hit && strcmp(argv[5], "fixed"))) return EXIT_FAILURE;
  if (mt) {
#ifdef GAUL_BENCH_TEST
    random_seed(87123);
    before = random_get_state();
#endif
    t.rng = ga_mt19937_create(seed);
    if (!t.rng) return EXIT_FAILURE;
  } else random_seed(seed);
  stream(&t);
  if (t.budget) {
    pop = ga_genesis_bitstring(SIZE, 1, n, generation, NULL, NULL, NULL, score,
        mt ? seed_bits : ga_seed_bitstring_random, NULL,
        mt ? select_one : ga_select_one_bestof2, mt ? select_two : ga_select_two_bestof2,
        mt ? mutate : multi ? ga_mutate_bitstring_multipoint : ga_mutate_bitstring_singlepoint,
        mt ? crossover : single ? ga_crossover_bitstring_singlepoints :
            ga_crossover_bitstring_doublepoints, NULL, &t);
    if (!pop) return EXIT_FAILURE;
    ga_population_set_parameters(pop, GA_SCHEME_DARWIN,
                                 elite ? GA_ELITISM_ONE_PARENT_SURVIVES : GA_ELITISM_PARENTS_DIE,
                                 0.9, 0.1, 0.0);
    if (multi) ga_population_set_allele_mutation_prob(pop, 1.0 / n);
    ga_evolution(pop, INT_MAX);
    if (!stopped(&t)) t.failure = "extinction";
    snapshot(pop, t.partial || t.failure ? "partial" : "final");
    ga_extinction(pop);
  }
  stream(&t);
  if (mt) {
    ga_mt19937_destroy(t.rng);
#ifdef GAUL_BENCH_TEST
    after = random_get_state();
    if (memcmp(before.v, after.v, sizeof before.v) || before.j != after.j ||
        before.k != after.k || before.x != after.x) t.failure = "global_rng";
#endif
  }
  if (peak_bytes() > 1073741824.0) t.failure = "resource";
  printf("end %u %u %d %.0f %s\n", t.calls, t.hit, t.peak_size, peak_bytes(),
         t.failure ? t.failure : t.stop_on_hit && t.hit ? "target" : "budget");
  return fflush(stdout) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
