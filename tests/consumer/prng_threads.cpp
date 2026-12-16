/* Race a writer against readers of the single shared GAUL stream. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <gaul.h>

#if defined(HAVE_PTHREADS) || defined(USE_OPENMP) || defined(_WIN32)
static random_state expected[4];

static void check(const void *snapshot)
{
  for (const auto &state : expected)
    if (std::memcmp(snapshot, &state, sizeof state) == 0) return;
  std::fprintf(stderr, "Observed a partial PRNG snapshot\n");
  std::abort();
}

static void read_snapshots()
{
  for (int i = 0; i < 2000; ++i) {
    const char *bytes = random_get_state_str();
    random_state state = random_get_state();
    check(bytes);
    check(&state);
    if (!random_isinit()) std::abort();
  }
}

int main()
{
  random_seed(1);
  expected[0] = random_get_state();
  random_rand();
  expected[1] = random_get_state();
  random_seed(23091975);
  expected[2] = random_get_state();
  random_rand();
  expected[3] = random_get_state();
  const char *saved = random_get_state_str();
  std::thread first(read_snapshots), second(read_snapshots);
  for (int i = 0; i < 2000; ++i) {
    random_seed(1);
    random_rand();
    random_set_state(expected[2]);
    random_rand();
    random_set_state_str(reinterpret_cast<char *>(&expected[0]));
  }
  first.join();
  second.join();
  return std::memcmp(saved, &expected[3], sizeof expected[3]) == 0 ? 0 : 1;
}
#else
int main() { return 77; }
#endif
