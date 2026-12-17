/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Exercise independent PSO contexts through the installed C interface. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <thread>
#include <vector>
#include <gaul.h>

#define CHECK(test) do { if (!(test)) { \
  std::fprintf(stderr, "PSO context line %d: %s\n", __LINE__, #test); \
  std::abort(); \
} } while (0)

using Point = std::array<double, 3>;
using Context = std::unique_ptr<ga_pso_context, decltype(&ga_pso_destroy)>;

struct Trace {
  std::vector<Point> points;
  std::vector<ga_pso_result> progress;
  std::vector<unsigned> words;
  size_t cancel = 0, fail = 0;
  bool flat = false, draw = false;
  int slope = 0;
  double bad = NAN;
};

static double score(const double *x, size_t d, void *data)
{
  Trace &t = *static_cast<Trace *>(data);
  CHECK(d == 3);
  t.points.push_back({{x[0], x[1], x[2]}});
  if (t.draw) t.words.push_back(random_rand());
  if (t.points.size() == t.fail) return t.bad;
  if (t.flat) return -1;
  if (t.slope) return t.slope*double(t.points.size());
  return x[0]*x[0] + x[1]*x[1] + x[2]*x[2];
}

static int observe(const ga_pso_result *r, void *data)
{
  Trace &t = *static_cast<Trace *>(data);
  CHECK(r->evaluations == t.points.size() && r->evaluations == t.progress.size()+1);
  t.progress.push_back(*r);
  return t.cancel != r->evaluations;
}

static ga_pso_options options(ga_pso_generator generator, uint32_t seed)
{
  ga_pso_options o;
  CHECK(ga_pso_defaults(&o, GA_PSO_SELECTED) == GA_PSO_OK);
  o.generator = generator;
  o.seed = seed;
  o.progress = observe;
  return o;
}

static Context create(const ga_pso_options &o, Trace &t)
{
  const double lo[] = {0, 0, 0}, hi[] = {1, 1, 1};
  ga_pso_context *c = nullptr;
  CHECK(ga_pso_create(&c, 3, lo, hi, score, &t, &o) == GA_PSO_OK);
  CHECK(c && t.points.empty() && t.progress.empty());
  return Context(c, ga_pso_destroy);
}

static bool same(const ga_pso_result &a, const ga_pso_result &b)
{
  return a.best_value == b.best_value && a.evaluations == b.evaluations &&
    a.sweeps == b.sweeps && a.best_evaluation == b.best_evaluation &&
    a.first_hit == b.first_hit && a.restarts == b.restarts &&
    a.replacements == b.replacements;
}

static void compare(const Trace &a, const Trace &b)
{
  CHECK(a.points == b.points && a.progress.size() == b.progress.size());
  for (size_t i = 0; i < a.progress.size(); ++i)
    CHECK(same(a.progress[i], b.progress[i]));
}

/* Independently reconstruct positions and the first inertial movement.
 * More than 624 MT words and multiple wraps of the built-in ring. */
static void stream(ga_pso_generator generator, uint32_t seed)
{
  ga_pso_options o = options(generator, seed);
  o.particles = 257;
  o.inertia = o.velocity_limit = 1;
  o.cognitive = o.social = 0;
  Trace t;
  {
    auto c = create(o, t);
    CHECK(ga_pso_step(c.get()) == GA_PSO_OK);
    CHECK(ga_pso_step(c.get()) == GA_PSO_OK);
  }
  CHECK(t.points.size() == 2*o.particles);
  std::mt19937 mt(seed);
  if (generator == GA_PSO_BUILTIN) random_seed(seed);
  auto unit = [&]() {
    if (generator == GA_PSO_BUILTIN) return std::ldexp(double(random_rand()), -32);
    const uint64_t high = mt() >> 5;
    const uint64_t low = mt() >> 6;
    return std::ldexp(double((high << 26) | low), -53);
  };
  for (size_t i = 0; i < o.particles; ++i)
    for (double x : t.points[i]) CHECK(x == unit());
  for (size_t i = 0; i < o.particles; ++i)
    for (size_t j = 0; j < 3; ++j) {
      // The swarm stores velocity as a double before the first sweep.
      // Round here too, so the addition cannot fuse with the product.
      const volatile double v = 0.2*(2*unit()-1);
      double next = t.points[i][j]+v;
      CHECK(t.points[i+o.particles][j] == std::max(0.0, std::min(1.0, next)));
    }
}

static void isolation(ga_pso_generator generator)
{
  const auto o = options(generator, 42);
  Trace control, t;
  auto reference = create(o, control);
  CHECK(ga_pso_run(reference.get(), 99) == GA_PSO_OK);
  random_seed(987);
  std::vector<unsigned> expected;
  for (int i = 0; i < 99; ++i) expected.push_back(random_rand());
  const random_state end = random_get_state();
  random_seed(987);
  t.draw = true;
  {
    auto c = create(o, t);
    CHECK(ga_pso_run(c.get(), 99) == GA_PSO_OK);
  }
  const random_state actual = random_get_state();
  CHECK(t.words == expected && !std::memcmp(&actual, &end, sizeof(end)));
  compare(control, t);
}

static void read_result(ga_pso_context *c, const Trace &t)
{
  Point point = {{-1, -2, -3}};
  ga_pso_result r = {};
  r.evaluations = 123;
  const auto saved = r;
  const auto old = point;
  CHECK(ga_pso_get_result(c, &r, point.data(), 2) == GA_PSO_INVALID);
  CHECK(same(saved, r) && point == old);
  if (t.points.empty()) {
    CHECK(ga_pso_get_result(c, &r, point.data(), 3) == GA_PSO_EMPTY);
    CHECK(same(saved, r) && point == old);
    return;
  }
  CHECK(ga_pso_get_result(c, &r, point.data(), 3) == GA_PSO_OK);
  CHECK(same(r, t.progress.back()));
  CHECK(r.best_evaluation && r.best_evaluation <= t.points.size());
  CHECK(point == t.points[r.best_evaluation-1]);
}

/* Exhaust every possible pause through initialisation and two sweeps.
 * Include the next complete sweep to detect a stale guide or RNG cursor. */
static void split(ga_pso_generator generator)
{
  auto o = options(generator, 23091975);
  const size_t n = o.particles;
  Trace control;
  auto ref = create(o, control);
  CHECK(ga_pso_run(ref.get(), 4*n) == GA_PSO_OK);
  for (size_t cut = 0; cut <= 3*n; ++cut) {
    Trace t;
    t.cancel = cut;
    auto c = create(o, t);
    if (cut) CHECK(ga_pso_run(c.get(), 4*n) == GA_PSO_CANCELLED);
    CHECK(t.points.size() == cut);
    read_result(c.get(), t);
    CHECK(ga_pso_run(c.get(), 0) == GA_PSO_OK);
    read_result(c.get(), t);
    CHECK(ga_pso_step(c.get()) == GA_PSO_OK);
    CHECK(t.points.size() == (cut/n+1)*n);
    CHECK(ga_pso_run(c.get(), 4*n-t.points.size()) == GA_PSO_OK);
    compare(control, t);
  }
  Trace example;
  auto c = create(o, example);
  CHECK(ga_pso_run(c.get(), 7) == GA_PSO_OK);
  CHECK(ga_pso_step(c.get()) == GA_PSO_OK);
  CHECK(ga_pso_run(c.get(), 23) == GA_PSO_OK);
  CHECK(example.points.size() == 43 && example.progress.back().sweeps == 1);
  CHECK(ga_pso_run(c.get(), 37) == GA_PSO_OK);
  compare(control, example);
}

static void replacement(ga_pso_generator generator)
{
  auto o = options(generator, 1234);
  o.particles = 8;
  o.inertia = o.cognitive = 0;
  o.social = 1;
  o.velocity_limit = 1;
  o.restart = GA_PSO_PARTIAL;
  Trace ref, t;
  ref.flat = t.flat = true;
  auto a = create(o, ref);
  auto b = create(o, t);
  CHECK(ga_pso_run(a.get(), 832) == GA_PSO_OK);
  CHECK(ga_pso_run(b.get(), 808) == GA_PSO_OK);
  CHECK(t.progress.back().sweeps == 100 && !t.progress.back().restarts);
  t.cancel = 810;
  CHECK(ga_pso_step(b.get()) == GA_PSO_CANCELLED);
  CHECK(t.progress.back().restarts == 1 && t.progress.back().replacements == 1);
  read_result(b.get(), t);
  CHECK(ga_pso_step(b.get()) == GA_PSO_OK);
  CHECK(t.points.size() == 816 && t.progress.back().replacements == 2);
  CHECK(ga_pso_run(b.get(), 16) == GA_PSO_OK);
  compare(ref, t);
}

static void terminal(ga_pso_generator generator)
{
  auto o = options(generator, 1);
  ga_pso_result r;
  Point x;
  for (double bad : {double(NAN), double(INFINITY), -double(INFINITY)}) {
    for (size_t fail : {1u, 20u, 21u}) {
      Trace t;
      t.fail = fail;
      t.bad = bad;
      auto c = create(o, t);
      CHECK(ga_pso_run(c.get(), UINT64_MAX) == GA_PSO_BAD_SCORE);
      CHECK(ga_pso_step(c.get()) == GA_PSO_BAD_SCORE);
      CHECK(ga_pso_run(c.get(), 0) == GA_PSO_BAD_SCORE);
      CHECK(t.points.size() == fail && t.progress.size() == fail-1);
      auto status = ga_pso_get_result(c.get(), &r, x.data(), 3);
      if (fail == 1) CHECK(status == GA_PSO_EMPTY);
      else {
        CHECK(status == GA_PSO_OK && r.evaluations == fail);
        CHECK(r.best_evaluation == t.progress.back().best_evaluation);
        CHECK(x == t.points[r.best_evaluation-1]);
      }
    }
  }
  for (auto direction : {GA_PSO_MINIMIZE, GA_PSO_MAXIMIZE}) {
    for (size_t stop : {1u, 20u, 27u, 40u}) {
      Trace t;
      t.slope = direction == GA_PSO_MINIMIZE ? -1 : 1;
      t.cancel = stop;
      o.direction = direction;
      o.use_target = 1;
      o.target = t.slope*double(stop);
      auto c = create(o, t);
      CHECK(ga_pso_run(c.get(), stop-1) == GA_PSO_OK);
      CHECK(ga_pso_run(c.get(), 1) == GA_PSO_TARGET);
      CHECK(ga_pso_step(c.get()) == GA_PSO_TARGET);
      CHECK(ga_pso_run(c.get(), 0) == GA_PSO_TARGET);
      CHECK(t.points.size() == stop && t.progress.size() == stop-1);
      CHECK(ga_pso_get_result(c.get(), &r, x.data(), 3) == GA_PSO_OK);
      CHECK(r.first_hit == stop && r.best_evaluation == stop && x == t.points.back());
      CHECK(r.evaluations == stop && r.sweeps == (stop == 40 ? 1u : 0u));
      CHECK(r.best_value == o.target);
    }
  }
}

static void independent(ga_pso_generator left, ga_pso_generator right)
{
  const auto a = options(left, 0), b = options(right, UINT32_MAX);
  Trace ra, rb, ta, tb, pa, pb;
  auto run = [](const ga_pso_options &o, Trace &t) {
    auto c = create(o, t);
    CHECK(ga_pso_run(c.get(), 4096) == GA_PSO_OK);
  };
  run(a, ra);
  run(b, rb);
  CHECK(ra.points.front() != rb.points.front());
  auto x = create(a, ta);
  auto y = create(b, tb);
  for (int i = 0; i < 256; ++i) {
    CHECK(ga_pso_run(x.get(), 16) == GA_PSO_OK);
    CHECK(ga_pso_run(y.get(), 13) == GA_PSO_OK);
  }
  x.reset();
  CHECK(ga_pso_run(y.get(), 768) == GA_PSO_OK);
  compare(ra, ta);
  compare(rb, tb);
  std::thread first([&]() { run(a, pa); });
  std::thread second([&]() { run(b, pb); });
  first.join();
  second.join();
  compare(ra, pa);
  compare(rb, pb);
}

int main()
{
  const ga_pso_generator generators[] = {GA_PSO_BUILTIN, GA_PSO_MT19937};
  CHECK(!random_isinit());
  for (auto g : generators) {
    for (auto other : generators) independent(g, other);
    CHECK(!random_isinit());
  }
  for (auto g : generators) {
    for (uint32_t seed : {0u, 1u, 23091975u, UINT32_MAX}) stream(g, seed);
    isolation(g);
    split(g);
    replacement(g);
    terminal(g);
  }
  return 0;
}
