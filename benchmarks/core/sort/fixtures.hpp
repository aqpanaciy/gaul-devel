/* Adapted from GAUL-merge-study at e6358f3. */
/* Release-mode correctness checks and paired measurements. */
#include "study.h"
#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

#include <unordered_map>
#include <vector>

#define CHECK(x)                                                                                   \
  do {                                                                                             \
    if (!(x)) {                                                                                    \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #x);                                         \
      std::abort();                                                                                \
    }                                                                                              \
  } while (0)

using Clock = std::chrono::steady_clock;
using Order = std::vector<entity *>;

static int rank3(population *, entity *a, population *, entity *b)
{
  return (a->fitness > b->fitness) - (a->fitness < b->fitness);
}

struct Fixture {
  population pop{};
  std::vector<entity> items;
  Order ids, order;

  Fixture(int n, int keep, GArank rank) : items(n), ids(n), order(n)
  {
    pop.size = n;
    pop.stable_size = keep;
    pop.max_size = n;
    pop.rank = rank;
    pop.entity_array = ids.data();
    pop.entity_iarray = order.data();
    uint32_t state = 12345678;
    for (int i = 0; i < n; ++i) {
      state = state * 1664525u + 1013904223u;
      items[i].fitness = (state >> 16) % 65;
      order[i] = ids[i] = &items[i];
    }
  }

  Order sorted(study_mode mode)
  {
    std::copy(ids.begin(), ids.end(), order.begin());
    study_reset(mode);
    CHECK(ga_population_sort(&pop));
    CHECK(pop.size == int(ids.size()) && pop.entity_iarray == order.data());
    for (int i = 0; i < pop.size; ++i)
      CHECK(pop.entity_array[i] == &items[i]);
    return order;
  }
};

static study_stats counters()
{
  study_stats out;
  study_stats_read(&out);
  return out;
}

struct Trace {
  std::vector<uint64_t> events;
};

static Trace *trace(population *pop) { return static_cast<Trace *>(pop->data); }

static uint64_t bits(entity *item)
{
  uint64_t word;
  std::memcpy(&word, item->chromosome[0], sizeof(word));
  return word;
}

static boolean generation(int g, population *p)
{
  auto &events = trace(p)->events;
  events.push_back(g);
  std::unordered_map<entity *, int> ids;
  for (int i = 0; i < p->max_size; ++i)
    if (p->entity_array[i])
      ids[p->entity_array[i]] = i;
  for (int i = 0; i < p->size; ++i) {
    entity *item = p->entity_iarray[i];
    events.push_back(ids.at(item));
    events.push_back(static_cast<uint64_t>(item->fitness));
    events.push_back(bits(item));
  }
  return TRUE;
}

static boolean score(population *p, entity *item)
{
  int total = 0;
  for (int i = 0; i < 64; ++i)
    total += ga_bit_get(static_cast<gaulbyte *>(item->chromosome[0]), i) ? 1 : 0;
  item->fitness = total;
  if (p->data)
    trace(p)->events.push_back('E');
  return TRUE;
}

static boolean one(population *p, entity **a)
{
  trace(p)->events.push_back('1');
  return ga_select_one_bestof2(p, a);
}

static boolean two(population *p, entity **a, entity **b)
{
  trace(p)->events.push_back('2');
  return ga_select_two_bestof2(p, a, b);
}

static void mutation(population *p, entity *a, entity *b)
{
  trace(p)->events.push_back('M');
  trace(p)->events.push_back(bits(a));
  ga_mutate_bitstring_singlepoint(p, a, b);
}

static void crossover(population *p, entity *a, entity *b, entity *c, entity *d)
{
  trace(p)->events.push_back('C');
  trace(p)->events.push_back(bits(a));
  trace(p)->events.push_back(bits(b));
  ga_crossover_bitstring_doublepoints(p, a, b, c, d);
}

static unsigned seed;
static uint64_t evolve(int n, int generations, GArank rank, Trace *log)
{
  random_seed(seed);
  population *p = ga_genesis_bitstring(
      n, 1, 64, log ? generation : nullptr, nullptr, nullptr, nullptr, score,
      ga_seed_bitstring_random, nullptr, log ? one : ga_select_one_bestof2,
      log ? two : ga_select_two_bestof2, log ? mutation : ga_mutate_bitstring_singlepoint,
      log ? crossover : ga_crossover_bitstring_doublepoints, nullptr, log);
  CHECK(p);
  p->rank = rank;
  ga_population_set_parameters(p, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_DIE, 0.9, 0.1, 0.0);
  CHECK(ga_evolution(p, generations) == generations);
  uint64_t best = bits(p->entity_iarray[0]);
  ga_extinction(p);
  study_finish();
  return best;
}

static const study_mode modes[] = {INTEGRATED, REVERSE_OPT, INSERT_OPT, COUNT_OPT, REUSE,  ALL_OPT,
                                   BLOCK4,     BLOCK8,      BLOCK16,    BLOCK32,   BLOCK64};
static const char *names[] = {"gaul", "reverse", "insert16", "count", "reuse", "all",
                              "ins4", "ins8",    "ins16",    "ins32", "ins64"};
