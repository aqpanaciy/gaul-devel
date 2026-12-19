/* Check the serial survival boundary, including the array before trimming. */
#include "fixtures.hpp"
extern "C" {
#include "../../../tests/survival/study.h"
}
#include <functional>
#include <string>

using Tags = std::vector<int>;
using Calls = std::vector<std::pair<int, int>>;
static Calls actual;
static Tags ranked;
static int evaluations;
static Clock::time_point begin_sort, end_sort;

static int tag(entity *item) { return static_cast<int *>(item->chromosome[0])[0]; }

static int custom(population *a, entity *x, population *b, entity *y)
{
  CHECK(a == b);
  actual.emplace_back(tag(x), tag(y));
  return rank3(a, x, b, y);
}

static boolean rescore(population *p, entity *item)
{
  CHECK(tag(item) == evaluations && evaluations < p->orig_size);
  ++evaluations;
  item->fitness += 100;
  return TRUE;
}

static void capture(population *p, int after)
{
  if (after)
    for (int i = 0; i < p->size; ++i)
      ranked.push_back(tag(p->entity_iarray[i]));
}

static void timer(population *, int after) { (after ? end_sort : begin_sort) = Clock::now(); }

static const char *policies[] = {"", "survive", "one", "die", "rescore", "best", "pareto"};

struct Boundary {
  int n, total, policy;
  bool callback, fallback;
  std::vector<int> scores;
  Tags order, survivors;
  Calls expected;

  Boundary(int size, int rule, bool user)
      : n(size), total(n + 19 * n / 10), policy(rule), callback(user), scores(total)
  {
    unsigned state = seed;
    for (int &x : scores) {
      state = state * 1664525u + 1013904223u;
      x = (state >> 16) % 65;
    }
    std::stable_sort(scores.begin(), scores.begin() + n, std::greater<int>());
    for (int i = 0; i < total; ++i) {
      if (policy == GA_ELITISM_RESCORE_PARENTS && i < n)
        scores[i] += 100;
      if (policy == GA_ELITISM_PARENTS_DIE && i < n)
        continue;
      if (policy == GA_ELITISM_ONE_PARENT_SURVIVES && i && i < n)
        continue;
      order.push_back(i);
    }
    fallback = callback || n < (int(order.size()) - 1) / 2;
    auto better = [this](int a, int b) { return scores[a] > scores[b]; };
    Tags canonical(order);
    std::stable_sort(canonical.begin(), canonical.end(), better);
    if (!fallback)
      order = canonical;
    else {
      int end = int(order.size()) - 1;
      bool moved = true;
      for (int left = 0; moved && left <= n && left < end; ++left) {
        moved = false;
        for (int j = end; j > left; --j) {
          if (callback)
            expected.emplace_back(order[j], order[j - 1]);
          if (better(order[j], order[j - 1])) {
            std::swap(order[j], order[j - 1]);
            moved = true;
          }
        }
        if (!left)
          continue;
        moved = false;
        for (int j = left + 1; j < end; ++j) {
          if (callback)
            expected.emplace_back(order[j], order[j + 1]);
          if (better(order[j + 1], order[j])) {
            std::swap(order[j], order[j + 1]);
            moved = true;
          }
        }
        --end;
      }
    }
    CHECK(std::equal(order.begin(), order.begin() + n, canonical.begin()));
    // The first 1.5N tags trade off two objectives. The rest are dominated.
    int spare = n - (policy == GA_ELITISM_BEST_SET_SURVIVE ? 2 : 0);
    for (int i : order) {
      bool protect = (policy == GA_ELITISM_PARETO_SET_SURVIVE && i < 3 * n / 2) ||
                     (policy == GA_ELITISM_BEST_SET_SURVIVE && (i == 0 || i == 3 * n / 2 - 1));
      if (protect || (policy != GA_ELITISM_PARETO_SET_SURVIVE && spare > 0)) {
        survivors.push_back(i);
        if (!protect)
          --spare;
      }
    }
    CHECK(int(survivors.size()) == (policy == GA_ELITISM_PARETO_SET_SURVIVE ? 3 * n / 2 : n));
  }

  void run(int idx, int round, bool timed) const
  {
    population *p = ga_population_new(n, 1, 1);
    CHECK(p);
    p->chromosome_constructor = ga_chromosome_integer_allocate;
    p->chromosome_destructor = ga_chromosome_integer_deallocate;
    p->evaluate = rescore;
    p->rank = callback ? custom : ga_rank_fitness;
    p->elitism = ga_elitism_type(policy);
    if (policy == GA_ELITISM_BEST_SET_SURVIVE || policy == GA_ELITISM_PARETO_SET_SURVIVE)
      ga_population_set_fitness_dimensions(p, 2);
    Tags ids;
    for (int i = 0; i < total; ++i) {
      entity *e = ga_get_free_entity(p);
      static_cast<int *>(e->chromosome[0])[0] = i;
      e->fitness = scores[i] - (policy == GA_ELITISM_RESCORE_PARENTS && i < n ? 100 : 0);
      if (p->fitness_dimensions) {
        e->fitvector[0] = i < 3 * n / 2 ? i + 1 : 0;
        e->fitvector[1] = i < 3 * n / 2 ? 3 * n / 2 - i : 0;
      }
      ids.push_back(ga_get_entity_id_from_rank(p, i));
    }
    p->orig_size = n;
    evaluations = 0;
    actual.clear();
    ranked.clear();
    study_reset(modes[idx]);
    study_hook(timed ? timer : capture);
    auto start = Clock::now();
    study_native(p, SERIAL);
    auto stop = Clock::now();
    study_hook(nullptr);
    auto st = counters();
    CHECK(st.sorts == 1 && st.fallbacks == unsigned(fallback));
    CHECK(evaluations == (policy == GA_ELITISM_RESCORE_PARENTS ? n : 0));
    CHECK(actual == expected && (timed || ranked == order));
    CHECK(p->size == int(survivors.size()));
    std::vector<bool> live(total);
    uint64_t hash = UINT64_C(14695981039346656037);
    for (int i = 0; i < p->size; ++i) {
      int t = survivors[i];
      auto e = p->entity_iarray[i];
      CHECK(tag(e) == t && e->fitness == scores[t] && p->entity_array[ids[t]] == e);
      live[t] = true;
      hash = (hash ^ uint64_t(t)) * UINT64_C(1099511628211);
    }
    for (int i = p->size; i < total; ++i)
      CHECK(!p->entity_iarray[i]);
    for (int i = 0; i < total; ++i)
      CHECK(live[i] == (p->entity_array[ids[i]] != nullptr));
    if (timed && round >= 0) {
      CHECK(start <= begin_sort && begin_sort <= end_sort && end_sort <= stop);
      auto ns = [](Clock::duration d) {
        return std::chrono::duration<double, std::nano>(d).count();
      };
      printf("%s,%d,%u,%d,%s,%s,%zu,%d,%d,%.0f,%.0f,%.0f,%.0f,%016llx\n", policies[policy], n, seed,
             round, names[idx],
             fallback     ? "shuffle"
             : st.counted ? "direct"
                          : "merge",
             order.size(), p->size, evaluations, ns(stop - start), ns(begin_sort - start),
             ns(end_sort - begin_sort), ns(stop - end_sort), (unsigned long long)hash);
    }
    CHECK(ga_extinction(p));
    study_finish();
  }
};

int main(int argc, char **argv)
{
  CHECK(argc == 2);
  if (std::string(argv[1]) == "check") {
    seed = 12345678;
    for (int p = 1; p <= 6; ++p)
      for (bool user : {false, true}) {
        Boundary f(100, p, user);
        for (int j = 0; j < 11; ++j)
          f.run(j, -1, false);
        printf("%s custom=%d comparisons=%zu survivors=%zu\n", policies[p], int(user),
               f.expected.size(), f.survivors.size());
      }
    return 0;
  }
  CHECK(std::string(argv[1]) == "time");
  puts("policy,n,seed,round,mode,path,pool,survivors,evaluations,ns,before,sort,after,order");
  for (int s = 0; s < 5; ++s) {
    seed = 12345678 + s * 104729;
    for (int size : {100, 1000}) {
      for (int p = 1; p <= 6; ++p) {
        Boundary f(size, p, false);
        f.run(0, -1, false);
        f.run(3, -1, false);
        for (int r = -1; r < 6; ++r)
          for (int k = 0; k < 2; ++k)
            f.run((r + k + 1) % 2 ? 3 : 0, r, true);
      }
    }
    fflush(stdout);
  }
}
