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
#include <thread>
#include <unordered_map>
#include <vector>

#define CHECK(x) do { if (!(x)) { \
  std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::abort(); \
} } while (0)

using Clock = std::chrono::steady_clock;
using Order = std::vector<entity *>;

static int rank3(population *, entity *a, population *, entity *b)
{
  return (a->fitness > b->fitness) - (a->fitness < b->fitness);
}

static int low_first(population *a, entity *x, population *b, entity *y)
{
  CHECK(a == b);
  return x->fitness < y->fitness ? INT_MAX : x->fitness > y->fitness ? INT_MIN : 0;
}

struct Fixture {
  population pop{};
  std::vector<entity> items;
  Order ids, order;

  Fixture(int n, int keep, GArank rank) : items(n), ids(n), order(n) {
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

  Order sorted(study_mode mode) {
    std::copy(ids.begin(), ids.end(), order.begin());
    study_reset(mode);
    CHECK(ga_population_sort(&pop));
    CHECK(pop.size == int(ids.size()) && pop.entity_iarray == order.data());
    for (int i = 0; i < pop.size; ++i) CHECK(pop.entity_array[i] == &items[i]);
    return order;
  }
};

static study_stats counters()
{
  study_stats out;
  study_stats_read(&out);
  return out;
}

static int nested(population *a, entity *x, population *b, entity *y)
{
  population *inner = static_cast<population *>(a->data);
  /* Wait until the candidate is active, past the ordered-input preflight. */
  if (inner && (counters().allocations || counters().fallbacks)) {
    a->data = nullptr;
    CHECK(ga_population_sort(inner));
  }
  return rank3(a, x, b, y);
}

static void concurrent(study_mode mode, GArank rank)
{
  Fixture f(500, 500, rank);
  Order expected = f.sorted(SHUFFLE);
  for (int i = 0; i < 50; ++i) CHECK(f.sorted(mode) == expected);
}

/* Start with a rank array unrelated to entity ID. Exercise run boundaries,
 * long winning streaks on either side, ties across runs and deep stacks. */
static void check_runs(study_mode mode, GArank rank)
{
  for (int n : {63, 64, 65, 127, 128, 129, 511, 512, 513, 4095, 65537}) {
    Fixture f(n, n, rank);
    Order by_id = f.ids;
    f.pop.entity_array = by_id.data();
    std::rotate(f.ids.begin(), f.ids.begin()+n/3, f.ids.end());
    for (int pattern = 0; pattern < 5; ++pattern) {
      for (int i = 0; i < n; ++i) {
        double values[] = {double(i/3), double((n-i)/3), double(i%67),
                           double((i*13)%127), double((i/47)%2 ? i%47 : 47-i%47)};
        f.ids[i]->fitness = values[pattern];
      }
      Order expected = f.ids;
      std::stable_sort(expected.begin(), expected.end(), [&](entity *a, entity *b) {
        return rank(&f.pop, a, &f.pop, b) > 0;
      });
      if (n <= 513) CHECK(f.sorted(SHUFFLE) == expected);
      CHECK(f.sorted(mode) == expected && counters().fallbacks == 0);
      if (expected == f.ids) CHECK(counters().allocations == 0);
    }
  }
}

static int record_pair(population *p, entity *a, population *q, entity *b)
{
  Order &calls = *static_cast<Order *>(p->data);
  calls.push_back(a);
  calls.push_back(b);
  return low_first(p, a, q, b);
}

static void check_callback_order()
{
  for (int keep : {4, 97}) {
    Fixture f(97, keep, record_pair);
    Order baseline, actual;
    f.pop.data = &baseline;
    Order expected = f.sorted(SHUFFLE);
    f.pop.data = &actual;
    CHECK(f.sorted(INTEGRATED) == expected);
    CHECK(!baseline.empty() && actual == baseline);
    CHECK(counters().allocations == 0 && counters().fallbacks == 1);
  }
}

static void contract(study_mode mode)
{
  /* MinGW can put an import thunk in a constant initializer list. GAUL
   * recognizes the two-valued built-in rank by its actual DLL address. */
  for (int policy = 0; policy < 3; ++policy) {
    GArank rank = policy == 0 ? ga_rank_fitness : policy == 1 ? rank3 : low_first;
    CHECK((rank == ga_rank_fitness) == (policy == 0));
    bool legacy = mode == INTEGRATED && policy != 0;
    if (!legacy) check_runs(mode, rank);
    for (int n = 0; n <= 40; ++n) {
      for (int k = 0; k <= n; ++k) {
        Fixture f(n, k, rank);
        for (int kind = 0; kind < 6; ++kind) {
          for (int i = 0; i < n; ++i) {
            double scores[] = {double(i), double(n-i), 7., double((i*7)%4),
                               i%2 ? -0. : 0., double((i*13 + k*3)%17)};
            f.items[i].fitness = scores[kind];
          }
          Order expected = f.sorted(SHUFFLE);
          CHECK(f.sorted(mode) == expected);
          if (k == n) {
            Order stable = f.ids;
            std::stable_sort(stable.begin(), stable.end(), [&](entity *a, entity *b) {
              return rank(&f.pop, a, &f.pop, b) > 0;
            });
            CHECK(expected == stable);
          }
        }
      }
    }
    Fixture f(16, 4, rank);
    for (int i = 0; i < 16; ++i) f.items[i].fitness = rank == low_first ? -i : i;
    Order old = f.sorted(SHUFFLE);
    Order full = f.sorted(FORCE_FULL);
    CHECK(full != old && std::equal(full.begin(), full.begin()+4, old.begin()));
    CHECK(f.sorted(mode) == old && counters().fallbacks == 1);
    f.pop.stable_size = 16;
    old = f.sorted(SHUFFLE);
    Fixture large(129, 129, rank);
    Order want = large.sorted(SHUFFLE);
    CHECK(large.sorted(mode) == want);
    CHECK(counters().allocations == (legacy ? 0u : 1u));
    CHECK(counters().fallbacks == (legacy ? 1u : 0u));
    if (mode == INTRO) {
      CHECK(large.sorted(FORCE_HEAP) == want && counters().heaps == 1);
      CHECK(counters().peak == 129*sizeof(int));
    }
    auto failure = mode == INTEGRATED ? FAIL_INTEGRATED :
                   mode == INTRO ? FAIL_INTRO :
                   mode == TIM ? FAIL_TIM : mode == MERGE ? FAIL_MERGE : FAIL_ALLOC;
    CHECK(large.sorted(failure) == want && counters().fallbacks == 1);
    for (double bad : {std::numeric_limits<double>::quiet_NaN(), HUGE_VAL, -HUGE_VAL}) {
      f.items[5].fitness = bad;
      old = f.sorted(SHUFFLE);
      CHECK(f.sorted(mode) == old && counters().fallbacks == 1);
    }
  }
  Fixture outer(80, 80, nested), inner(84, 84, mode == INTEGRATED ? ga_rank_fitness : low_first);
  Order expected = outer.sorted(SHUFFLE);
  CHECK(outer.sorted(mode) == expected);
  size_t outer_bytes = counters().peak;
  Order inside = inner.sorted(SHUFFLE);
  CHECK(inner.sorted(mode) == inside);
  size_t inner_bytes = counters().peak;
  std::copy(inner.ids.begin(), inner.ids.end(), inner.order.begin());
  outer.pop.data = &inner.pop;
  CHECK(outer.sorted(mode) == expected && inner.order == inside);
  CHECK(counters().allocations == (mode == INTEGRATED ? 1u : 2u));
  CHECK(counters().peak == outer_bytes + inner_bytes);
  std::thread a(concurrent, mode, mode == INTEGRATED ? ga_rank_fitness : rank3), b(concurrent, mode, low_first);
  a.join();
  b.join();
}

struct Trace {
  std::vector<uint64_t> events;
  uint64_t comparisons = 0;
};

static Trace *trace(population *pop) { return static_cast<Trace *>(pop->data); }

static int counted(population *p, entity *a, population *q, entity *b)
{
  ++trace(p)->comparisons;
  return rank3(p, a, q, b);
}

static void check_intro()
{
  /* The 18-element example in sort.c crosses the insertion threshold. */
  const int sample[] = {34, 7, 23, 32, 5, 62, 12, 9, 1, 88, 45, 19, 3, 77, 50, 14, 29, 41};
  Fixture example(18, 18, low_first);
  for (int i = 0; i < 18; ++i) example.items[i].fitness = sample[i];
  Order expected = example.sorted(SHUFFLE);
  CHECK(example.sorted(INTRO) == expected);

  /* One preflight comparison plus every insertion in reverse order. */
  Fixture small(17, 17, counted);
  Trace log;
  small.pop.data = &log;
  for (int i = 0; i < 17; ++i) small.items[i].fitness = i;
  expected = small.ids;
  std::reverse(expected.begin(), expected.end());
  CHECK(small.sorted(INTRO) == expected && log.comparisons == 1+17*16/2);

  /* Left rotation makes each median-of-three the second smallest.
   * Exercise genuine depth exhaustion on an offset subarray. */
  Fixture skew(128, 128, low_first);
  for (int i = 0; i < 128; ++i) skew.items[i].fitness = (i+1)%128;
  expected = skew.sorted(SHUFFLE);
  CHECK(skew.sorted(INTRO) == expected);
  CHECK(counters().heaps == 1 && counters().fallbacks == 0);
}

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
    if (p->entity_array[i]) ids[p->entity_array[i]] = i;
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
  if (p->data) trace(p)->events.push_back('E');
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

static uint64_t evolve(int n, int generations, GArank rank, Trace *log)
{
  random_seed(12345678);
  population *p = ga_genesis_bitstring(n, 1, 64, log ? generation : nullptr,
      nullptr, nullptr, nullptr, score, ga_seed_bitstring_random, nullptr,
      log ? one : ga_select_one_bestof2, log ? two : ga_select_two_bestof2,
      log ? mutation : ga_mutate_bitstring_singlepoint,
      log ? crossover : ga_crossover_bitstring_doublepoints, nullptr, log);
  CHECK(p);
  p->rank = rank;
  ga_population_set_parameters(p, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_DIE, 0.9, 0.1, 0.0);
  CHECK(ga_evolution(p, generations) == generations);
  uint64_t best = bits(p->entity_iarray[0]);
  ga_extinction(p);
  return best;
}

static void measure(int n, int gens, bool custom, bool compare, bool intro = false, bool integrated = false)
{
  const bool evolution = gens > 0;
  const int repeat = evolution ? 1 : n == 16 ? 1000 : n == 100 ? 100 : 1;
  GArank rank = custom ? rank3 : ga_rank_fitness;
  Fixture f(n, n, counted);
  const study_mode original[] = {SHUFFLE, GUARDED, MERGE, TIM};
  const study_mode trial[] = {SHUFFLE, MERGE, INTRO};
  const study_mode library[] = {SHUFFLE, INTEGRATED};
  const auto modes = integrated ? library : intro ? trial : original;
  const int count = integrated ? 2 : intro ? 3 : compare ? 4 : 2;
  Trace logs[4];
  study_stats stats[4];
  Order order[4];
  uint64_t best[4] = {};
  for (int i = 0; i < count; ++i) {
    const bool direct = modes[i] == INTEGRATED && !custom;
    study_reset(modes[i]);
    f.pop.rank = direct ? ga_rank_fitness : counted;
    if (evolution) best[i] = evolve(n, gens, f.pop.rank, &logs[i]);
    else {
      f.pop.data = &logs[i];
      order[i] = f.sorted(modes[i]);
    }
    stats[i] = counters();
    CHECK(logs[0].events == logs[i].events && best[0] == best[i] && order[0] == order[i]);
    CHECK(stats[0].sorts == stats[i].sorts);
    if (direct) {
      /* The integrated comparator never calls a callback. Count comparisons
       * with the equivalent prototype in a separate, untimed pass. */
      Trace proxy;
      study_reset(MERGE);
      if (evolution) {
        CHECK(evolve(n, gens, counted, &proxy) == best[i]);
        CHECK(proxy.events == logs[i].events);
      } else {
        f.pop.rank = counted;
        f.pop.data = &proxy;
        CHECK(f.sorted(MERGE) == order[i]);
      }
      logs[i].comparisons = proxy.comparisons;
    }
    if (modes[i] == INTEGRATED && custom) {
      CHECK(stats[i].fallbacks == stats[i].sorts);
      CHECK(logs[i].comparisons == logs[0].comparisons);
    }
  }
  f.pop.rank = rank;
  f.pop.data = nullptr;
  for (int pair = -1; pair < 30; ++pair) {
    double ns[4];
    for (int pass = 0; pass < count; ++pass) {
      int i = (pass + pair + count) % count;
      study_reset(modes[i]);
      auto start = Clock::now();
      if (evolution) {
        uint64_t actual = evolve(n, gens, rank, nullptr);
        ns[i] = std::chrono::duration<double, std::nano>(Clock::now()-start).count();
        CHECK(actual == best[i]);
      } else {
        for (int j = 0; j < repeat; ++j) {
          std::copy(f.ids.begin(), f.ids.end(), f.order.begin());
          ga_population_sort(&f.pop);
        }
        ns[i] = std::chrono::duration<double, std::nano>(Clock::now()-start).count()/repeat;
        CHECK(f.order == order[i]);
      }
      CHECK(counters().sorts == stats[i].sorts * repeat);
      CHECK(counters().allocations == stats[i].allocations * repeat);
      CHECK(counters().fallbacks == stats[i].fallbacks * repeat);
      CHECK(counters().heaps == stats[i].heaps * repeat);
    }
    if (pair < 0) continue;
    if (compare) {
      const char *names[] = {"shuffle", "qsort", "merge", "tim", "intro", "integrated"};
      for (int i = 0; i < count; ++i) {
        std::printf("%s,%s,%d,%d,%d,%s,%.3f,%llu,%zu,%u,%u,%u",
            evolution ? "evolution" : "sort", custom ? "custom" : "default",
            n, gens, pair, names[modes[i]], ns[i], (unsigned long long)logs[i].comparisons,
            stats[i].peak, stats[i].sorts, stats[i].allocations, stats[i].fallbacks);
        if (intro) std::printf(",%u", stats[i].heaps);
        std::putchar('\n');
      }
    } else std::printf("%s,%s,%d,%d,%d,%.3f,%.3f,%llu,%llu,%zu,%u,%u,%u\n",
        evolution ? "evolution" : "sort", custom ? "custom" : "default",
        n, gens, pair, ns[0], ns[1],
        (unsigned long long)logs[0].comparisons, (unsigned long long)logs[1].comparisons,
        stats[1].peak, stats[1].sorts, stats[1].allocations, stats[1].fallbacks);
    std::fflush(stdout);
  }
}

int main(int argc, char **argv)
{
  check_intro();
  check_callback_order();
  for (auto mode : {GUARDED, MERGE, TIM, INTRO, INTEGRATED}) {
    contract(mode);
    if (argc != 1) continue;
    Trace a, b;
    study_reset(SHUFFLE);
    evolve(100, 100, ga_rank_fitness, &a);
    study_reset(mode);
    evolve(100, 100, ga_rank_fitness, &b);
    CHECK(a.events == b.events);
  }
  if (argc == 1) return 0;
  CHECK(argc == 2);
  const bool recheck = !std::strcmp(argv[1], "--recheck");
  const bool intro = !std::strcmp(argv[1], "--intro");
  const bool repeat_small = !std::strcmp(argv[1], "--integrated-small");
  const bool integrated = repeat_small || !std::strcmp(argv[1], "--integrated");
  const bool compare = integrated || intro || !std::strcmp(argv[1], "--compare") || recheck;
  const bool small = !std::strcmp(argv[1], "--small");
  CHECK(compare || small || !std::strcmp(argv[1], "--bench"));
  if (compare)
    std::printf("case,rank,n,generations,pair,algorithm,ns,comparisons,peak_bytes,sorts,allocations,fallbacks%s\n",
                intro ? ",heaps" : "");
  else
    std::puts("case,rank,n,generations,pair,shuffle_ns,guarded_ns,shuffle_comparisons,"
              "guarded_comparisons,peak_bytes,sorts,allocations,fallbacks");
  if (repeat_small) {
    for (bool custom : {false, true}) {
      measure(16, 3, custom, true, false, true);
      measure(16, 100, custom, true, false, true);
      measure(100, 100, custom, true, false, true);
    }
    return 0;
  }
  if (recheck) {
    measure(16, 3, false, true);
    measure(100, 100, false, true);
    return 0;
  }
  if (small || compare)
    for (bool custom : {false, true}) measure(16, 100, custom, compare, intro, integrated);
  if (!small)
    for (int n : {16, 100, 1000, 10000})
      for (int gens : {0, n == 100 ? 100 : 3})
        for (bool custom : {false, true}) measure(n, gens, custom, compare, intro, integrated);
}
