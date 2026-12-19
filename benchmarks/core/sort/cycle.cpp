/* Compare complete trajectories before timing the same seed. */
#include "fixtures.hpp"

int main(int argc, char **argv)
{
  const int n = argc == 2 ? std::atoi(argv[1]) : 1000;
  CHECK(n == 100 || n == 1000 || n == 10000);
  const int count = n == 10000 ? 2 : 6;
  const int order[] = {0, 3, 1, 2, 4, 5};
  puts("n,seed,round,mode,ns,best,sorts,shuffle,direct,hash,events");
  for (int s = 0; s < 5; ++s) {
    seed = 12345678 + s * 104729;
    Trace baseline;
    uint64_t best = 0;
    for (int j = 0; j < count; ++j) {
      Trace current;
      study_reset(modes[order[j]]);
      auto word = evolve(n, 3, ga_rank_fitness, &current);
      if (!j) {
        best = word;
        baseline.events.swap(current.events);
      } else {
        CHECK(best == word && baseline.events == current.events);
      }
    }
    for (int round = -1; round < 6; ++round) {
      for (int j = 0; j < count; ++j) {
        int idx = order[(j + round + count) % count];
        study_reset(modes[idx]);
        auto start = Clock::now();
        auto word = evolve(n, 3, ga_rank_fitness, nullptr);
        auto ns = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
        auto st = counters();
        CHECK(word == best && st.sorts == 4 && st.fallbacks == 0);
        if (round >= 0)
          printf("%d,%u,%d,%s,%.0f,%016llx,%u,%u,%u,%u,%zu\n", n, seed, round, names[idx], ns,
                 (unsigned long long)word, st.sorts, st.fallbacks, st.counted, st.hashed,
                 baseline.events.size());
      }
      fflush(stdout);
    }
  }
}
