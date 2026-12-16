/* Regression cases for the installed, built-in GAUL generator. */
#include <gaul.h>
#include <float.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
  if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
  } \
} while (0)

/* The 26th draw hits the boundary without injecting a synthetic state. */
static void before_word(unsigned int word, int preceding)
{
  unsigned int seed = word == 0 ? 3227496774u : 2377957143u;
  int i;
  random_seed(seed);
  for (i = 0; i < 25 - preceding; ++i) (void)random_rand();
}

static void replay(unsigned int word)
{
  random_state saved, binary;
  unsigned int words[128];
  int i;
  before_word(word, 0);
  saved = random_get_state();
  CHECK(random_get_state_str_len() == sizeof binary);
  memcpy(&binary, random_get_state_str(), sizeof binary);
  for (i = 0; i < 128; ++i) words[i] = random_rand();
  CHECK(words[0] == word);
  random_set_state(saved);
  for (i = 0; i < 128; ++i) CHECK(random_rand() == words[i]);
  random_set_state_str((char *)&binary);
  for (i = 0; i < 128; ++i) CHECK(random_rand() == words[i]);
}

static void invalid_state(int binary)
{
  random_state saved = random_get_state(), bad, after;
  int field, limit, accepted = 0;
  for (field = 0; field < 3; ++field) {
    static const int invalid[] = {-1, RANDOM_NUM_STATE_VALS, INT_MIN, INT_MAX, 1};
    for (limit = 0; limit < 5; ++limit) {
      int index = invalid[limit]; /* 1 is in range but breaks cursor spacing. */
      bad = saved;
      bad.v[0] ^= 1u; /* Reject partial restores as well. */
      if (field == 0) bad.j = index;
      if (field == 1) bad.k = index;
      if (field == 2) bad.x = index;
      if (binary) random_set_state_str((char *)&bad);
      else random_set_state(bad);
      /* Never draw with an unchecked index. Restore before comparing. */
      after = random_get_state();
      random_set_state(saved);
      if (after.j != saved.j || after.k != saved.k || after.x != saved.x ||
          memcmp(after.v, saved.v, sizeof saved.v) != 0) {
        fprintf(stderr, "state changed for %c = %d\n", "jkx"[field], index);
        ++accepted;
      }
    }
  }
  CHECK(accepted == 0);
}

/* Native words captured with fa40a8b after 113 draws from seed 23091975.
   The next draw wraps j. Keep the fixture independent of the current
   struct layout and the current seeding implementation. */
static void legacy_snapshot(int binary)
{
  static const unsigned int words[] = {
    1503679864u, 216073581u, 648222028u, 1944667369u, 1539036096u,
    322142277u, 966428116u, 2899285633u, 107923592u, 323772061u,
    971317468u, 2913953689u, 151927760u, 455784565u, 1367354980u,
    4102066225u, 3716265368u, 3790727359u, 2782249027u, 4051781327u,
    3565410931u, 2106299743u, 2023933475u, 4240563795u, 4131758849u,
    3805344011u, 2826099497u, 4183333251u, 3960067217u, 3290269115u,
    1280874809u, 3842626483u, 2937946913u, 223908203u, 671726665u,
    2015182051u, 1750580913u, 956777499u, 2870334553u, 21071123u,
    63215425u, 189648331u, 1800811611u, 1107469850u, 3322411863u,
    1377303310u, 4131912243u, 3805804450u, 2228107461u, 2389358171u,
    2873110301u, 29399395u, 88201269u, 264606891u, 2025688319u,
    3030386500u, 501226193u, 56, 30, 54
  };
  random_state state = {0};
  unsigned int hash = 2166136261u;
  char *snapshot;
  int i;
  CHECK(sizeof words == sizeof state);
  CHECK(!random_isinit());
  random_set_state_str(NULL);
  random_set_state(state);
  CHECK(!random_isinit());
  if (binary) {
    unsigned int storage[61];
    char *unaligned = (char *)storage + 1;
    memcpy(unaligned, words, sizeof words);
    random_set_state_str(unaligned);
  } else {
    memcpy(&state, words, sizeof words);
    random_set_state(state);
  }
  CHECK(random_isinit());
  snapshot = random_get_state_str();
  CHECK(memcmp(snapshot, words, sizeof words) == 0);
  for (i = 0; i < 4096; ++i) hash = (hash ^ random_rand()) * 16777619u;
  CHECK(hash == 0x6cb2736cu);
  random_seed(1);
  CHECK(memcmp(snapshot, words, sizeof words) == 0);
  random_set_state_str(snapshot);
  CHECK(memcmp(random_get_state_str(), words, sizeof words) == 0);
}

static void pair(void)
{
  int i, seen[2] = {0};
  for (i = 0; i < 128; ++i) {
    int in[2] = {0, 1}, out[2] = {-1, -1};
    random_int_permutation(2, in, out);
    CHECK(out[0] == 0 || out[0] == 1);
    CHECK(out[1] == 1 - out[0]);
    seen[out[0]]++;
  }
  CHECK(seen[0] && seen[1]);
}

static void reuse(void)
{
  int in[8] = {0,1,2,3,4,5,6,7}, out[8], i, round;
  for (round = 0; round < 5; ++round) {
    int seen[8] = {0};
    random_int_permutation(8, in, out);
    for (i = 0; i < 8; ++i) {
      CHECK(in[i] == i);
      CHECK(out[i] >= 0 && out[i] < 8);
      CHECK(!seen[out[i]]);
      seen[out[i]] = 1;
    }
  }
}

static void shuffle(void)
{
  int input[3] = {7, -4, 23}, output[3], inplace[3], i, round;
  unsigned int orders = 0;
  /* Enumerate all six orders with a fixed stream. Compare both API modes. */
  for (round = 0; round < 128; ++round) {
    random_state saved = random_get_state();
    int index[3];
    memcpy(inplace, input, sizeof input);
    random_int_permutation(3, input, output);
    random_set_state(saved);
    random_int_permutation(3, inplace, inplace);
    for (i = 0; i < 3; ++i) {
      CHECK(inplace[i] == output[i]);
      for (index[i] = 0; index[i] < 3; ++index[i])
        if (input[index[i]] == output[i]) break;
      CHECK(index[i] < 3);
    }
    CHECK(index[0] != index[1] && index[0] != index[2] && index[1] != index[2]);
    orders |= 1u << (2 * index[0] + (index[1] > index[2]));
  }
  CHECK(orders == 63u);
  /* With three choices UINT32_MAX is the single excess word. */
  before_word(RANDOM_RAND_MAX, 0);
  random_int_permutation(3, input, output);
  before_word(RANDOM_RAND_MAX, 0);
  (void)random_rand();
  random_int_permutation(3, input, inplace);
  for (i = 0; i < 3; ++i) CHECK(output[i] == inplace[i]);
}

static void weighted_parents(int squared)
{
  population pop = {0};
  entity pool[4] = {0}, *slots[4], *mother, *father;
  int i, calls = 0, wrong = 0;
  for (i = 0; i < 4; ++i) slots[i] = &pool[i];
  pool[0].fitness = 2.0;
  pop.orig_size = pop.size = 4;
  pop.entity_iarray = slots;
  pop.crossover_ratio = 1.0;
  /* Finish each selection cycle so GAUL releases its permutation. */
  for (i = 0; i < 16; ++i) {
    pop.select_state = 0;
    while (!(squared ? ga_select_two_sussq : ga_select_two_sus)(&pop, &mother, &father)) {
      if (mother != slots[0] || father != slots[0]) ++wrong;
      ++calls;
    }
  }
  CHECK(calls > 0 && wrong == 0);
}

enum { parents = 120, generations = 500 };
static int seen_rank[parents], calls, distinct, first_bad;

static boolean score(population *pop, entity *e)
{
  (void)pop;
  e->fitness = 1.0;
  return TRUE;
}

static void crossover(population *pop, entity *mother, entity *father,
                      entity *daughter, entity *son)
{
  int rank = ga_get_entity_rank(pop, father);
  CHECK(rank >= 0 && rank < parents);
  CHECK(pop->generation == calls / parents + 1);
  if (calls % parents == 0) distinct = 0;
  if (seen_rank[rank] != pop->generation) {
    seen_rank[rank] = pop->generation;
    ++distinct;
  }
  ++calls;
  if (calls % parents == 0 && distinct != parents && !first_bad) {
    first_bad = pop->generation;
    fprintf(stderr, "generation %d: %d distinct ranks of %d\n",
            first_bad, distinct, parents);
  }
  ga_crossover_char_allele_mixing(pop, mother, father, daughter, son);
}

static void crowding(void)
{
  population *pop;
  random_seed(0);
  /* As in struggle_dc, with short genomes and constant fitness to isolate
     the permutation from changes in survivor ranking. */
  pop = ga_genesis_char(parents, 1, 8, NULL, NULL, NULL, NULL, score,
                        ga_seed_printable_random, NULL, ga_select_one_sus,
                        ga_select_two_sus, ga_mutate_printable_singlepoint_drift,
                        crossover, NULL, NULL);
  CHECK(pop);
  ga_population_set_parameters(pop, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_DIE,
                               0.9, 0.2, 0.0);
  ga_population_set_deterministiccrowding_parameters(pop, ga_compare_char_hamming);
  CHECK(ga_deterministiccrowding(pop, generations) == generations);
  ga_extinction(pop);
  CHECK(calls == generations * parents);
  CHECK(first_bad == 0);
}

static void linear_rank(const char *test)
{
  /* A spare, valid entity detects index N without an out-of-bounds read. */
  population pop = {0};
  entity pool[101] = {0}, *slots[101], *mother = NULL, *father = NULL;
  int i;
  for (i = 0; i <= 100; ++i) slots[i] = &pool[i];
  pop.orig_size = pop.size = 100;
  pop.entity_iarray = slots;
  pop.mutation_ratio = pop.crossover_ratio = 1.0;
  before_word(0, strcmp(test, "rank_father") == 0);
  if (strcmp(test, "rank_one") == 0) {
    ga_select_one_linearrank(&pop, &mother);
  } else {
    ga_select_two_linearrank(&pop, &mother, &father);
    CHECK(father && father != slots[100] && father != mother);
  }
  CHECK(mother && mother != slots[100]);
  if (strcmp(test, "rank_father") == 0) CHECK(father == slots[99]);
  else CHECK(mother == slots[99]);
}

static void small_groups(void)
{
  population pop = {0};
  entity only = {0}, *slots[] = {&only}, *mother = &only, *father = &only;
  CHECK(ga_select_one_linearrank(&pop, &mother) && !mother);
  CHECK(ga_select_two_linearrank(&pop, &mother, &father) && !mother && !father);
  pop.orig_size = pop.size = 1;
  pop.entity_iarray = slots;
  pop.mutation_ratio = 1.0;
  CHECK(!ga_select_one_linearrank(&pop, &mother) && mother == &only);
  CHECK(ga_select_two_linearrank(&pop, &mother, &father) && !mother && !father);
}

static void polar_zero(void)
{
  /* Force the first float pair to (0.5, 0.5). The polar transform
     must discard this pair before taking the logarithm. */
  random_state state = random_get_state();
  float result;
  int i;
  for (i = 0; i < 2; ++i) {
    state.v[(state.j + i) % RANDOM_NUM_STATE_VALS] = 0x80000000u;
    state.v[(state.k + i) % RANDOM_NUM_STATE_VALS] = 0;
  }
  random_set_state(state);
  CHECK(random_float_unit_uniform() == 0.5f);
  CHECK(random_float_unit_uniform() == 0.5f);
  result = random_float_unit_gaussian();
  CHECK(result >= -FLT_MAX && result <= FLT_MAX);
  random_set_state(state);
  CHECK(random_float_unit_gaussian() == result);
}

static void gaussian(int single)
{
  double sum = 0, squares = 0, mean, variance;
  int i;
  for (i = 0; i < 65536; ++i) {
    double x = single ? random_float_gaussian(0, 1) : random_gaussian(0, 1);
    sum += x;
    squares += x * x;
  }
  mean = sum / 65536;
  variance = squares / 65536 - mean * mean;
  fprintf(stderr, "seed 1: mean %.8g, variance %.8g\n", mean, variance);
  CHECK(mean > -0.05 && mean < 0.05);
  CHECK(variance > 0.9 && variance < 1.1);
  before_word(RANDOM_RAND_MAX, 0);
  CHECK((single ? random_float_gaussian(3, 0) : random_gaussian(3, 0)) == 3);
}

static void wide_range(void)
{
  unsigned int next;
  /* The first word for seed 1 is 2697212993, above INT_MAX. */
  CHECK(random_int_range(INT_MIN, INT_MAX) == 549729345);
  random_seed(1);
  CHECK(random_int_range(-11, 7) == -11 + (int)(2697212993u % 18u));
  CHECK(random_rand() == 3796672197u);
  before_word(0, 0);
  CHECK(random_int_range(INT_MIN, INT_MAX) == INT_MIN);
  before_word(RANDOM_RAND_MAX, 0);
  CHECK(random_int_range(INT_MIN, INT_MAX) == INT_MIN);
  before_word(RANDOM_RAND_MAX, 0);
  CHECK(random_int_range(INT_MIN, 0) == -1);
  before_word(RANDOM_RAND_MAX, 0);
  CHECK(random_int_range(-1, INT_MAX) == INT_MAX - 1);
  before_word(RANDOM_RAND_MAX, 0);
  CHECK(random_int_range(INT_MAX - 1, INT_MAX) == INT_MAX - 1);
  random_seed(1);
  next = random_rand();
  random_seed(1);
  CHECK(random_int_range(INT_MIN, INT_MIN) == INT_MIN);
  CHECK(random_int_range(INT_MAX, INT_MAX) == INT_MAX);
  CHECK(random_int_range(INT_MAX, INT_MIN) == INT_MAX);
  CHECK(random_rand() == next);
}

static void integer_operators(const char *test)
{
  population pop = {0};
  entity father = {0}, son = {0};
  int input, output, high;
  vpointer source = &input, dest = &output;
  father.chromosome = &source;
  son.chromosome = &dest;
  pop.num_chromosomes = pop.len_chromosomes = 1;
  pop.allele_mutation_prob = 1.0;
  pop.allele_min_integer = INT_MIN;
  pop.allele_max_integer = INT_MAX;
  if (strcmp(test, "integer_seed") == 0) {
    CHECK(ga_seed_integer_random(&pop, &son));
    CHECK(output == 549729345);
  }
  for (high = 0; high <= 1; ++high) {
    unsigned int word = high ? RANDOM_RAND_MAX : 0;
    input = high ? INT_MAX : INT_MIN;
    output = 0;
    if (strcmp(test, "integer_seed") == 0) {
      before_word(word, 0);
      CHECK(ga_seed_integer_random(&pop, &son));
      CHECK(output == INT_MIN); /* Both words reduce to zero modulo UINT_MAX. */
    } else if (strcmp(test, "integer_randomize") == 0) {
      before_word(word, 2); /* Chromosome and locus precede the allele. */
      ga_mutate_integer_singlepoint_randomize(&pop, &father, &son);
      CHECK(output == input);
    } else {
      before_word(word, 0);
      if (strcmp(test, "integer_drift") == 0)
        ga_mutate_integer_singlepoint_drift(&pop, &father, &son);
      else if (strcmp(test, "integer_multi") == 0)
        ga_mutate_integer_multipoint(&pop, &father, &son);
      else {
        /* Force random_int(3) to select increment (1) or decrement (2). */
        random_state state = random_get_state();
        state.v[state.j] = high ? 1u : 2u;
        state.v[state.k] = 0;
        random_set_state(state);
        ga_mutate_integer_allpoint(&pop, &father, &son);
      }
      CHECK(output == (high ? INT_MIN : INT_MAX));
    }
    if (son.data) slink_free_all(son.data);
    son.data = NULL;
  }
}

#define CASE(name) (strcmp(argv[1], #name) == 0)
int main(int argc, char **argv)
{
  int i;
  CHECK(argc == 2);
  if (CASE(legacy) || CASE(legacy_binary)) {
    legacy_snapshot(CASE(legacy_binary));
    return EXIT_SUCCESS;
  }
  random_seed(1);
  if (CASE(endpoints)) {
    CHECK(RANDOM_RAND_MAX == 0xffffffffu);
    before_word(0, 0);
    CHECK(random_rand() == 0);
    before_word(RANDOM_RAND_MAX, 0);
    CHECK(random_rand() == RANDOM_RAND_MAX);
  } else if (CASE(replay)) {
    replay(0);
    replay(RANDOM_RAND_MAX);
  } else if (CASE(empty)) {
    int in = 1, out = -1;
    random_int_permutation(0, &in, &out);
    CHECK(out == -1);
    random_int_permutation(1, &in, &out);
    CHECK(out == in);
  } else if (CASE(pair)) pair();
  else if (CASE(reuse)) reuse();
  else if (CASE(shuffle)) shuffle();
  else if (CASE(sus) || CASE(sussq)) weighted_parents(CASE(sussq));
  else if (CASE(crowding)) crowding();
  else if (CASE(rank_small)) small_groups();
  else if (CASE(polar_zero)) polar_zero();
  else if (CASE(state) || CASE(state_binary)) invalid_state(CASE(state_binary));
  else if (CASE(rank_one) || CASE(rank_mother) || CASE(rank_father)) linear_rank(argv[1]);
  else if (CASE(gaussian) || CASE(gaussian_float)) gaussian(CASE(gaussian_float));
  else if (CASE(wide_range)) wide_range();
  else if (CASE(integer_seed) || CASE(integer_randomize) || CASE(integer_drift) ||
           CASE(integer_multi) || CASE(integer_all)) integer_operators(argv[1]);
  else if (CASE(full)) {
    float first = random_float_full();
    int varied = 0;
    CHECK(first >= FLT_MIN && first <= FLT_MAX);
    for (i = 0; i < 1024; ++i) {
      float f = random_float_full();
      CHECK(f >= FLT_MIN && f <= FLT_MAX);
      if (f != first) varied = 1;
    }
    CHECK(varied);
  } else if (CASE(full_max)) {
    before_word(0, 0);
    CHECK(random_float_full() == FLT_MIN);
    before_word(RANDOM_RAND_MAX, 0);
    CHECK(random_float_full() == FLT_MAX);
  } else if (CASE(probability)) {
    before_word(RANDOM_RAND_MAX, 0);
    CHECK(random_boolean_prob(1.0));
    before_word(0, 0);
    CHECK(!random_boolean_prob(0.0));
  } else if (CASE(uniform) || CASE(uniform_float)) {
    double x;
    before_word(0, 0);
    x = CASE(uniform) ? random_unit_uniform() : random_float_unit_uniform();
    CHECK(x == 0);
    before_word(RANDOM_RAND_MAX, 0);
    x = CASE(uniform) ? random_unit_uniform() : random_float_unit_uniform();
    CHECK(x > 0.999 && x < 1);
  } else if (CASE(exponential) || CASE(exponential_float)) {
    for (i = 0; i < 2; ++i) {
      double x;
      before_word(i ? RANDOM_RAND_MAX : 0, 0);
      x = CASE(exponential) ? random_exponential() : random_float_exponential();
      CHECK(x >= 0 && x <= DBL_MAX);
    }
  } else return EXIT_FAILURE;
  return EXIT_SUCCESS;
}
