/* Exercise the default generator through the installed C API. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
  if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s failed (seed %u)\n", __FILE__, __LINE__, #expr, seed); \
    exit(EXIT_FAILURE); \
  } \
} while (0)

static void check_stream(unsigned int seed, const unsigned int first[4],
                         unsigned int expected_hash)
{
  unsigned int words[1000], hash = 2166136261u;
  random_state saved, binary;
  int i;

  random_seed(seed);
  CHECK(random_isinit());
  for (i = 0; i < 4; ++i) CHECK(random_rand() == first[i]);
  saved = random_get_state();
  /* The returned pointer aliases live storage. Copy all bytes, including
     embedded zeros, into an object aligned for random_set_state_str. */
  CHECK(random_get_state_str_len() == sizeof binary);
  memcpy(&binary, random_get_state_str(), sizeof binary);
  for (i = 0; i < 1000; ++i) {
    words[i] = random_rand();
    hash = (hash ^ words[i]) * 16777619u;
  }
  CHECK(hash == expected_hash);
  random_set_state(saved);
  for (i = 0; i < 1000; ++i) CHECK(random_rand() == words[i]);
  random_set_state_str((char *)&binary);
  for (i = 0; i < 1000; ++i) CHECK(random_rand() == words[i]);
}

static void check_ranges(unsigned int seed)
{
  int i, n;
  double d;
  float f;
  random_seed(seed);
  CHECK(random_int(0) == 0);
  CHECK(random_int_range(-3, -3) == -3);
  CHECK(random_int(1) == 0);
  for (i = 0; i < 1000; ++i) {
    CHECK(random_int(50000) < 50000);
    n = random_int_range(-11, 7);
    CHECK(n >= -11 && n < 7);
    d = random_unit_uniform();
    CHECK(d >= 0.0 && d <= 1.0);
    f = random_float_unit_uniform();
    CHECK(f >= 0.0f && f <= 1.0f);
    d = random_double_range(-4.0, 3.0);
    CHECK(d >= -4.0 && d <= 3.0);
    f = random_float_range(-4.0f, 3.0f);
    CHECK(f >= -4.0f && f <= 3.0f);
  }
}

static void check_gaussians(unsigned int seed)
{
  double first, next;
  float first_f, next_f;
  random_state saved;
  random_seed(seed);
  first = random_unit_gaussian();
  first_f = random_float_unit_gaussian();
  saved = random_get_state();
  next = random_unit_gaussian();
  next_f = random_float_unit_gaussian();
  random_set_state(saved);
  CHECK(random_unit_gaussian() == next);
  CHECK(random_float_unit_gaussian() == next_f);
  random_seed(seed);
  CHECK(random_unit_gaussian() == first);
  CHECK(random_float_unit_gaussian() == first_f);
  /* Reseed with an odd number of calls to each distribution. */
  random_seed(seed);
  CHECK(random_unit_gaussian() == first);
  CHECK(random_float_unit_gaussian() == first_f);
}

int main(void)
{
  /* Reference prefixes and word-wise hashes from GAUL 508ba4d. */
  static const unsigned int init[4] = {2697212993u, 3796672197u, 2800082513u, 4105280757u};
  static const unsigned int simplex[4] = {1279153481u, 3837460957u, 2922448793u, 177412301u};
  unsigned int seed = 1;
  CHECK(RANDOM_RAND_MAX == 0xffffffffu);
  CHECK(sizeof(random_state) == 240);
  random_init();
  CHECK(random_rand() == init[0]);
  check_stream(seed, init, 0x3627aff2u);
  check_ranges(seed);
  check_gaussians(seed);
  seed = 23091975;
  check_stream(seed, simplex, 0x225b879au);
  check_ranges(seed);
  check_gaussians(seed);
  return EXIT_SUCCESS;
}
