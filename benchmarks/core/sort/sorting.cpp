/* Every timing has an untimed full-order check and a postcondition. */
#include "fixtures.hpp"
#include <string>

static const char *patterns[] = {"ties65", "unique", "sorted",       "reverse",   "equal",
                                 "binary", "peak",   "reverse_ties", "fraction65"};

static void fill(Fixture &f, int pattern, int keys)
{
  unsigned state = seed;
  int n = f.pop.size;
  for (int i = 0; i < n; ++i) {
    state = state * 1664525u + 1013904223u;
    double x = (state >> 16) % 65;
    double values[] = {x,
                       double(state),
                       double(n - i),
                       double(i),
                       1.,
                       double(i % 2),
                       double(std::min(i, n - 1 - i)),
                       double(i / 4),
                       x * 0.37 - 18.5};
    f.items[i].fitness =
        keys ? (pattern ? (i % keys) * 0.37 - 18.5 : double(i % keys)) : values[pattern];
  }
  if (keys) {
    state = seed;
    for (int i = n - 1; i > 0; --i) {
      state = state * 1664525u + 1013904223u;
      std::swap(f.items[i].fitness, f.items[(state >> 8) % (i + 1)].fitness);
    }
  }
}

static Order full(const Fixture &f)
{
  Order out = f.ids;
  std::stable_sort(out.begin(), out.end(),
                   [](entity *a, entity *b) { return a->fitness > b->fitness; });
  return out;
}

// Preserve the historical partial tail and its asymmetric stopping rule.
static Order partial(const Fixture &f)
{
  Order a = f.ids;
  int right = f.pop.size - 1;
  bool changed = true;
  for (int left = 0; changed && left <= f.pop.stable_size && left < right; ++left) {
    changed = false;
    for (int i = right; i > left; --i) {
      if (a[i]->fitness > a[i - 1]->fitness) {
        std::swap(a[i], a[i - 1]);
        changed = true;
      }
    }
    if (!left)
      continue;
    changed = false;
    for (int i = left + 1; i < right; ++i) {
      if (a[i]->fitness < a[i + 1]->fitness) {
        std::swap(a[i], a[i + 1]);
        changed = true;
      }
    }
    --right;
  }
  return a;
}

static uint64_t fingerprint(const Fixture &f, const Order &a)
{
  uint64_t h = UINT64_C(14695981039346656037);
  for (auto *e : a)
    h = (h ^ uint64_t(e - f.items.data())) * UINT64_C(1099511628211);
  return h;
}

static const char *path(const study_stats &s, bool ordered)
{
  if (s.fallbacks)
    return "shuffle";
  if (s.reversals)
    return "reverse";
  if (s.counted)
    return "direct";
  if (s.hashed)
    return "hash";
  if (s.allocations)
    return "merge";
  return ordered ? "ordered" : "insert";
}

static void trial(const char *group, int n, int pattern, int keys, int keep,
                  const std::vector<int> &pick)
{
  Fixture f(n, keep, ga_rank_fitness);
  fill(f, pattern, keys);
  bool fallback = keep < (n - 1) / 2;
  auto sorted = full(f);
  auto expected = fallback ? partial(f) : sorted;
  CHECK(std::equal(sorted.begin(), sorted.begin() + keep, expected.begin()));
  const auto signature = fingerprint(f, expected);
  std::vector<study_stats> stats;
  for (int j : pick) {
    CHECK(f.sorted(modes[j]) == expected);
    stats.push_back(counters());
    CHECK(stats.back().fallbacks == unsigned(fallback));
  }
  int rep = std::max(1, 10000 / n);
  int count = int(pick.size());
  for (int r = -1; r < 6; ++r) {
    for (int k = 0; k < count; ++k) {
      int pos = (k + r + count) % count;
      int j = pick[pos];
      study_reset(modes[j]);
      if (!fallback) {
        std::copy(f.ids.begin(), f.ids.end(), f.order.begin());
        CHECK(ga_population_sort(&f.pop) && f.order == expected);
      }
      auto before = counters();
      auto start = Clock::now();
      for (int i = 0; i < rep; ++i) {
        std::copy(f.ids.begin(), f.ids.end(), f.order.begin());
        CHECK(ga_population_sort(&f.pop));
      }
      double ns = std::chrono::duration<double, std::nano>(Clock::now() - start).count() / rep;
      auto after = counters();
      CHECK(f.order == expected && after.sorts - before.sorts == unsigned(rep));
      CHECK(after.fallbacks - before.fallbacks == unsigned(rep * fallback));
      if (r >= 0)
        printf("%s,%s,%d,%d,%d,%u,%d,%s,%s,%.3f,%d,%zu,%u,%016llx\n", group,
               keys ? (pattern ? "fraction" : "integer") : patterns[pattern], n, keep, keys, seed,
               r, names[j], path(stats[pos], sorted == f.ids), ns, rep, stats[pos].peak,
               after.allocations - before.allocations, (unsigned long long)signature);
    }
  }
}

static void contract(int n)
{
  seed = 12345678;
  int gate = (n - 1) / 2;
  for (int keep : {0, gate - 1, gate, gate + 1, n}) {
    Fixture f(n, keep, ga_rank_fitness);
    for (int p = 0; p < 9; ++p) {
      fill(f, p, 0);
      bool fallback = keep < gate;
      auto ref = fallback ? partial(f) : full(f);
      for (auto m : modes) {
        CHECK(f.sorted(m) == ref);
        CHECK(counters().fallbacks == unsigned(fallback));
      }
    }
  }
  Fixture f(n, n, ga_rank_fitness);
  for (double x : {0., -0., double(NAN), double(INFINITY), -double(INFINITY)}) {
    fill(f, 0, 0);
    f.items[0].fitness = -0.;
    f.items[n / 2].fitness = x;
    auto ref = std::isfinite(x) ? full(f) : partial(f);
    for (auto m : modes) {
      CHECK(f.sorted(m) == ref);
      CHECK(counters().fallbacks == unsigned(!std::isfinite(x)));
    }
  }
  // Fail merge, direct counting and fractional bucket workspaces.
  for (int pattern : {1, 0, 8}) {
    fill(f, pattern, 0);
    auto ref = full(f);
    for (auto m : modes) {
      CHECK(f.sorted(m) == ref);
      bool needs_storage = counters().allocations != 0;
      study_reset(m);
      study_fail();
      std::copy(f.ids.begin(), f.ids.end(), f.order.begin());
      CHECK(ga_population_sort(&f.pop) && f.order == ref);
      CHECK(counters().fallbacks == unsigned(needs_storage));
    }
  }
  study_finish();
}

static void growth_failure()
{
  for (auto mode : {REUSE, ALL_OPT}) {
    Fixture small(128, 128, ga_rank_fitness), big(512, 512, ga_rank_fitness);
    auto expected = full(small);
    CHECK(small.sorted(mode) == expected && counters().allocations == 1);
    study_fail();
    std::copy(small.ids.begin(), small.ids.end(), small.order.begin());
    CHECK(ga_population_sort(&small.pop) && small.order == expected);
    CHECK(counters().allocations == 1 && counters().fallbacks == 0);
    CHECK(ga_population_sort(&big.pop) && big.order == full(big));
    CHECK(counters().fallbacks == 1);
    study_finish();
  }
}

int main(int argc, char **argv)
{
  CHECK(argc == 2);
  std::string group(argv[1]);
  if (group == "deep") {
    seed = 12345678;
    for (int keep : {3333, 4998, 4999, 5000}) {
      Fixture f(10000, keep, ga_rank_fitness);
      fill(f, 0, 0);
      auto sorted = full(f);
      auto ref = keep < 4999 ? partial(f) : sorted;
      CHECK(std::equal(sorted.begin(), sorted.begin() + keep, ref.begin()));
      for (auto mode : modes) {
        CHECK(f.sorted(mode) == ref);
        CHECK(counters().fallbacks == unsigned(keep < 4999));
      }
    }
    study_finish();
    puts("10000-element partial tails and threshold passed");
    return 0;
  }
  if (group == "check") {
    growth_failure();
    for (int n : {16, 17, 100, 127, 128, 257, 512, 1000}) {
      contract(n);
    }
    puts("boundary, special value and allocation checks passed");
    return 0;
  }
  CHECK(group == "full" || group == "partial" || group == "keys" || group == "blocks" ||
        group == "partial-small");
  puts("group,pattern,n,keep,keys,seed,round,mode,path,ns,rep,heap,allocations,order");
  for (int s = 0; s < 5; ++s) {
    seed = 12345678 + s * 104729;
    if (group == "keys") {
      for (int n : {128, 512, 1000, 10000})
        for (int k : {2, 8, 32, 65, 96, 97, 128, 256, 257, 512})
          if (k <= n)
            for (int p : {0, 1})
              trial("keys", n, p, k, n, {0, 3, 5});
    } else {
      for (int n : {16, 100, 1000, 10000}) {
        for (int p = 0; p < 9; ++p) {
          if (group == "partial" || (group == "partial-small" && n < 10000))
            trial("partial", n, p, 0, n / 3, {0});
          if (group == "full")
            trial("full", n, p, 0, n, {0, 1, 2, 3, 4, 5});
          if (group == "blocks" && p < 2)
            trial("blocks", n, p, 0, n, {0, 6, 7, 8, 9, 10});
        }
      }
    }
    fflush(stdout);
  }
  study_finish();
}
