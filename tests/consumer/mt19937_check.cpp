/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <cmath>
#include <cstdio>
#include <memory>
#include <random>
#include <gaul/mt19937.h>

#define CHECK(expr) do { \
  if (!(expr)) { \
    std::fprintf(stderr, "line %d: %s failed\n", __LINE__, #expr); \
    return false; \
  } \
} while (0)

using Stream = std::unique_ptr<ga_mt19937, decltype(&ga_mt19937_destroy)>;

static bool check_words(uint32_t seed, uint32_t expected_hash)
{
  Stream a(ga_mt19937_create(seed), ga_mt19937_destroy);
  Stream b(ga_mt19937_create(~seed), ga_mt19937_destroy);
  std::mt19937 reference(seed), other(~seed);
  uint32_t word, hash = 2166136261u;
  CHECK(a && b && a != b);
  for (int i = 1; i <= 10000; ++i) {
    CHECK(ga_mt19937_next(a.get(), &word) == 1);
    CHECK(word == reference());
    if (i <= 1000) hash = (hash ^ word) * 16777619u;
    if (i % 3 == 0) {
      CHECK(ga_mt19937_next(b.get(), &word) == 1);
      CHECK(word == other());
    }
  }
  CHECK(hash == expected_hash);
  CHECK(ga_mt19937_seed(b.get(), seed) == 1);
  reference.seed(seed);
  for (int i = 0; i < 1000; ++i) {
    CHECK(ga_mt19937_next(b.get(), &word) == 1);
    CHECK(word == reference());
  }
  return true;
}

static bool check_draws()
{
  Stream rng(ga_mt19937_create(5489u), ga_mt19937_destroy);
  std::mt19937 reference(5489u);
  uint32_t word = 42;
  double value = -1;
  CHECK(rng);
  ga_mt19937_destroy(nullptr);
  CHECK(!ga_mt19937_seed(nullptr, 1));
  CHECK(!ga_mt19937_next(nullptr, &word));
  CHECK(!ga_mt19937_next(rng.get(), nullptr));
  CHECK(!ga_mt19937_bounded(nullptr, 1, &word));
  CHECK(!ga_mt19937_bounded(rng.get(), 0, &word));
  CHECK(!ga_mt19937_bounded(rng.get(), 5, nullptr));
  CHECK(!ga_mt19937_uniform(nullptr, &value));
  CHECK(!ga_mt19937_uniform(rng.get(), nullptr));
  CHECK(word == 42 && value == -1);

  const uint32_t bounds[] = {1u, 2u, 50000u, 2147483649u, UINT32_MAX};
  unsigned int rejected = 0;
  for (uint32_t bound : bounds) {
    const uint32_t threshold = (0u - bound) % bound;
    for (int i = 0; i < 1000; ++i) {
      uint32_t x = reference();
      while (x < threshold) {
        ++rejected;
        x = reference();
      }
      CHECK(ga_mt19937_bounded(rng.get(), bound, &word) == 1);
      CHECK(word < bound && word == x % bound);
      CHECK(ga_mt19937_next(rng.get(), &word) == 1);
      CHECK(word == reference());
    }
  }
  CHECK(rejected > 0);
  for (int i = 0; i < 1000; ++i) {
    const uint64_t high = reference() >> 5;
    const uint64_t low = reference() >> 6;
    CHECK(ga_mt19937_uniform(rng.get(), &value) == 1);
    CHECK(value >= 0.0 && value < 1.0);
    CHECK(value == std::ldexp(static_cast<double>((high << 26) | low), -53));
    CHECK(ga_mt19937_next(rng.get(), &word) == 1);
    CHECK(word == reference());
  }
  return true;
}

int main()
{
  return check_words(0u, 0x5603bd8du) &&
         check_words(1u, 0x1f440b9bu) &&
         check_words(5489u, 0xcb0dc164u) &&
         check_words(23091975u, 0x9203f70bu) &&
         check_words(UINT32_MAX, 0xbd4fa0f5u) &&
         check_draws() ? 0 : 1;
}
