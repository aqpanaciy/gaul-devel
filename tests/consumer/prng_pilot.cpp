/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Paired sequential pilot. See docs/prng-pilot.md for the fixed protocol. */
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <gaul.h>

namespace {
struct Source {
  ga_mt19937 *mt;
  uint32_t seed;

  void reset() const {
    if (!mt) random_seed(seed);
    else if (!ga_mt19937_seed(mt, seed)) std::abort();
  }
  uint32_t word() const {
    if (!mt) return random_rand();
    uint32_t x;
    if (!ga_mt19937_next(mt, &x)) std::abort();
    return x;
  }
  unsigned index(unsigned bound) const {
    // All bounds in this experiment are powers of two.
    return word() % bound;
  }
  double coordinate() const {
    const uint64_t hi = word() >> 5;
    const uint64_t lo = word() >> 6;
    return std::ldexp(static_cast<double>((hi << 26) | lo), -52) - 1.0;
  }
};

struct Histogram {
  unsigned bins[256] = {};
  double chi2() const {
    double sum = 0;
    for (unsigned n : bins) {
      double d = n - 256.0;
      sum += d * d / 256.0;
    }
    return sum;
  }
};

void diagnostics(Source src)
{
  src.reset();
  Histogram low, high;
  const int count = 65536;
  unsigned bits[count], odd = 0, predicted = 0;
  double sx = 0, sy = 0, xx = 0, yy = 0, xy = 0, prev = 0;
  for (int i = 0; i < count; ++i) {
    const uint32_t w = src.word();
    ++low.bins[w & 255u];
    ++high.bins[w >> 24];
    bits[i] = w & 1u;
    odd += bits[i];
    if (i >= 56) predicted += bits[i] == (bits[i-56] ^ bits[i-25]);
    double y = w / 4294967296.0;
    if (i) {
      sx += prev;
      sy += y;
      xx += prev * prev;
      yy += y * y;
      xy += prev * y;
    }
    prev = y;
  }
  double n = count - 1;
  double rho = (n*xy - sx*sy) / std::sqrt((n*xx - sx*sx) * (n*yy - sy*sy));
  std::printf("%.8f,%.8f,%.10f,%.10f,%.10f,", low.chi2(), high.chi2(), rho,
              double(odd)/count, double(predicted)/(count-56));
  for (int i = 0; i < 256; ++i) std::putchar('0' + bits[i]);
}

template<typename T, int N>
double search(Source src, T (*sample)(Source), T (*mutate)(Source, T),
              double (*fitness)(const T *), int &evaluations)
{
  src.reset();
  T state[N];
  for (T &v : state) v = sample(src);
  double best = fitness(state);
  evaluations = 1;
  while (evaluations < 256) {
    T &v = state[src.index(N)];
    T old = v;
    v = mutate(src, v);
    double candidate = fitness(state);
    ++evaluations;
    if (candidate > best) best = candidate;
    else v = old;
  }
  return best;
}

double onemax(Source src, int &evaluations)
{
  return search<int, 64>(src, [](Source s) { return int(s.index(2)); },
      [](Source, int v) { return 1 - v; }, [](const int *bits) {
        int ones = 0;
        for (int i = 0; i < 64; ++i) ones += bits[i];
        return double(ones);
      }, evaluations);
}

double sphere(Source src, int &evaluations)
{
  return -search<double, 8>(src, [](Source s) { return s.coordinate(); },
      [](Source s, double) { return s.coordinate(); }, [](const double *x) {
        double sum = 0;
        for (int i = 0; i < 8; ++i) sum += x[i] * x[i];
        return -sum;
      }, evaluations);
}

bool measure(Source src, double (*task)(Source, int &))
{
  using Clock = std::chrono::steady_clock;
  int evaluations;
  double expected = task(src, evaluations);
  if (evaluations != 256) return false;
  double times[31];
  for (double &us : times) {
    auto start = Clock::now();
    double result = task(src, evaluations);
    us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    if (evaluations != 256 || result != expected) return false;
  }
  std::sort(times, times + 31);
  std::printf(",%.17g,%d,%.3f", expected, evaluations, times[15]);
  return true;
}
}

int main()
{
  std::unique_ptr<ga_mt19937, decltype(&ga_mt19937_destroy)>
      mt(ga_mt19937_create(0), ga_mt19937_destroy);
  if (!mt) return 1;
  std::puts("generator,seed,low_chi2,high_chi2,lag1,odd,xor_match,low_bits,"
            "onemax,onemax_evals,onemax_us,sphere,sphere_evals,sphere_us");
  for (uint32_t seed = 0; seed < 30; ++seed) {
    for (int order = 0; order < 2; ++order) {
      Source src = {(seed + order) % 2 ? mt.get() : nullptr, seed};
      std::printf("%s,%u,", src.mt ? "MT19937" : "GAUL", seed);
      diagnostics(src);
      if (!measure(src, onemax) || !measure(src, sphere)) return 1;
      std::putchar('\n');
    }
  }
  return 0;
}
