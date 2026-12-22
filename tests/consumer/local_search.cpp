/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#include <gaul.h>

#define CHECK(x) do { if (!(x)) { \
  std::fprintf(stderr, "Local search line %d: %s\n", __LINE__, #x); \
  std::exit(EXIT_FAILURE); \
} } while (0)

using Point = std::array<double, 2>;
static const Point lo = {{-3, 1}}, hi = {{5, 2}};

struct Trace {
  std::vector<Point> points;
  size_t cancel = 0, fail = 0, progress = 0;
  bool maximize = false, flat = false, improving = false;
};

static double score(const double *x, size_t n, void *userdata)
{
  Trace &t = *static_cast<Trace *>(userdata);
  CHECK(n == 2);
  for (size_t j = 0; j < n; ++j) CHECK(x[j] >= lo[j] && x[j] <= hi[j]);
  t.points.push_back({{x[0], x[1]}});
  if (t.points.size() == t.fail) return NAN;
  if (t.flat) return 1;
  if (t.improving) return -double(t.points.size());
  double y = x[1]-1.5;
  return (t.maximize ? -1 : 1)*(x[0]*x[0]+y*y);
}

static int record(const ga_pso_result *r, void *userdata)
{
  Trace &t = *static_cast<Trace *>(userdata);
  CHECK(r->evaluations == t.points.size() && ++t.progress == r->evaluations);
  CHECK(r->best_evaluation && r->best_evaluation <= r->evaluations);
  return t.cancel != r->evaluations;
}

static ga_pso_context *swarm(Trace &t, ga_pso_generator gen, bool target = false)
{
  ga_pso_options o;
  CHECK(ga_pso_defaults(&o, GA_PSO_CLASSIC) == GA_PSO_OK);
  o.particles = 8;
  o.generator = gen;
  o.seed = 21;
  o.direction = t.maximize ? GA_PSO_MAXIMIZE : GA_PSO_MINIMIZE;
  o.progress = record;
  o.use_target = target;
  o.target = -10;
  ga_pso_context *p;
  CHECK(ga_pso_create(&p, 2, lo.data(), hi.data(), score, &t, &o) == GA_PSO_OK);
  CHECK(ga_pso_refine(p, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_INVALID);
  CHECK(ga_pso_run(p, 3) == GA_PSO_OK);
  CHECK(ga_pso_refine(p, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_INVALID);
  CHECK(ga_pso_step(p) == GA_PSO_OK && t.points.size() == 8);
  return p;
}

static void compare(ga_local_method method, ga_pso_generator gen, bool maximize)
{
  Trace a, b;
  a.maximize = b.maximize = maximize;
  auto p = swarm(a, gen);
  ga_pso_result r, direct;
  Point start, best, other;
  CHECK(ga_pso_get_result(p, &r, start.data(), 2) == GA_PSO_OK);
  ga_local_options o = {};
  o.seed = 21;
  o.generator = gen;
  o.direction = maximize ? GA_PSO_MAXIMIZE : GA_PSO_MINIMIZE;
  o.progress = record;
  ga_local_context *s;
  Point lower = lo, upper = hi, initial = start;
  CHECK(ga_local_create(&s, 2, lower.data(), upper.data(), initial.data(),
                        method, 0.1, score, &b, &o) == GA_PSO_OK);
  initial = lower = upper = {{0, 0}};
  o.progress = nullptr;
  CHECK(ga_local_run(s, 0) == GA_PSO_OK && b.points.empty());
  CHECK(ga_local_get_result(s, &direct, other.data(), 2) == GA_PSO_EMPTY);
  CHECK(ga_local_run(s, 501) == GA_PSO_OK && b.points.front() == start);
  CHECK(ga_local_get_result(s, &direct, other.data(), 1) == GA_PSO_INVALID);
  CHECK(ga_local_get_result(s, &direct, other.data(), 2) == GA_PSO_OK);
  CHECK(direct.evaluations == 501 && !direct.sweeps && direct.best_value*direct.best_value < 1e-16);
  ga_local_destroy(s);

  a.cancel = 10;
  CHECK(ga_pso_refine(p, method, 0.1, 0) == GA_PSO_OK);
  CHECK(ga_pso_refine(p, method, 0.1, 100) == GA_PSO_CANCELLED);
  CHECK(a.points.size() == 10);
  for (int i = 2; i < 500; ++i) CHECK(ga_pso_refine(p, method, 0.1, 1) == GA_PSO_OK);
  CHECK(a.points.size() == 508 && b.points.size() == 501);
  for (int i = 1; i <= 500; ++i) CHECK(a.points[i+7] == b.points[i]);
  CHECK(ga_pso_get_result(p, &r, best.data(), 2) == GA_PSO_OK);
  CHECK(best == other && r.best_value == direct.best_value && !r.sweeps);
  CHECK(r.best_evaluation == direct.best_evaluation+7 && r.evaluations == 508);
  CHECK(ga_pso_step(p) == GA_PSO_OK);
  CHECK(ga_pso_get_result(p, &r, best.data(), 2) == GA_PSO_OK);
  CHECK(r.sweeps == 1 && r.evaluations == 516);
  ga_pso_destroy(p);
}

static void unchanged(ga_local_method method, ga_pso_generator gen)
{
  Trace a, b;
  a.flat = b.flat = true;
  auto x = swarm(a, gen);
  auto y = swarm(b, gen);
  CHECK(ga_pso_refine(x, method, 0.5, 9) == GA_PSO_OK);
  CHECK(ga_pso_run(x, 80) == GA_PSO_OK && ga_pso_run(y, 80) == GA_PSO_OK);
  for (size_t i = 8; i < 88; ++i) CHECK(a.points[i+9] == b.points[i]);
  CHECK(ga_pso_refine(x, method, 0.5, 11) == GA_PSO_OK);
  Trace c;
  c.flat = true;
  auto z = swarm(c, gen);
  CHECK(ga_pso_refine(z, method, 0.5, 20) == GA_PSO_OK);
  for (size_t i = 17; i < 28; ++i) CHECK(a.points[i+80] == c.points[i]);
  ga_pso_destroy(x);
  ga_pso_destroy(y);
  ga_pso_destroy(z);
}

static void stops(ga_local_method method)
{
  Trace t;
  t.improving = true;
  t.cancel = 10;
  auto p = swarm(t, GA_PSO_BUILTIN, true);
  CHECK(ga_pso_refine(p, method, 0.1, 10) == GA_PSO_TARGET);
  CHECK(t.progress == 9 && ga_pso_step(p) == GA_PSO_TARGET);
  ga_pso_result r;
  Point point;
  CHECK(ga_pso_get_result(p, &r, point.data(), 2) == GA_PSO_OK);
  CHECK(r.first_hit == 10 && r.best_value == -10 && point == t.points.back());
  ga_pso_destroy(p);

  Trace f;
  f.fail = 9;
  p = swarm(f, GA_PSO_MT19937);
  CHECK(ga_pso_refine(p, method, 0.1, 2) == GA_PSO_BAD_SCORE);
  CHECK(ga_pso_run(p, 1) == GA_PSO_BAD_SCORE && f.progress == 8);
  CHECK(ga_pso_get_result(p, &r, point.data(), 2) == GA_PSO_OK);
  CHECK(r.evaluations == 9 && r.best_evaluation <= 8);
  ga_pso_destroy(p);

  Trace d;
  d.cancel = 1;
  d.fail = 3;
  ga_local_context *s;
  ga_local_options o = {};
  o.progress = record;
  CHECK(ga_local_create(&s, 2, lo.data(), hi.data(), lo.data(), method,
                        0.2, score, &d, &o) == GA_PSO_OK);
  CHECK(ga_local_run(s, 20) == GA_PSO_CANCELLED);
  CHECK(ga_local_run(s, 20) == GA_PSO_BAD_SCORE);
  CHECK(ga_local_run(s, 0) == GA_PSO_BAD_SCORE && d.points.size() == 3);
  ga_local_destroy(s);
}

static void rebase()
{
  Trace t;
  t.improving = true;
  auto p = swarm(t, GA_PSO_BUILTIN);
  for (auto method : {GA_LOCAL_HILL, GA_LOCAL_SIMPLEX, GA_LOCAL_HILL}) {
    Point previous = t.points.back();
    CHECK(ga_pso_refine(p, method, 0.1, 1) == GA_PSO_OK);
    if (method == GA_LOCAL_HILL) CHECK(t.points.back()[0] == previous[0]);
  }
  CHECK(ga_pso_step(p) == GA_PSO_OK);
  Point leader = t.points.back();
  CHECK(ga_pso_refine(p, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_OK);
  CHECK(t.points.back()[0] == leader[0]);
  CHECK(t.points.back()[1] == std::fmin(2.0, leader[1]+0.1));
  ga_pso_destroy(p);
}

static void arguments()
{
  Trace t;
  ga_local_context *s = nullptr;
  ga_local_options o = {};
  Point start = {{-4, 1}};
  CHECK(ga_local_create(&s, 2, lo.data(), hi.data(), start.data(), GA_LOCAL_HILL,
                        0.1, score, &t, nullptr) == GA_PSO_INVALID && !s);
  start = lo;
  for (double step : {0.0, -0.5, double(NAN), double(INFINITY)})
    CHECK(ga_local_create(&s, 2, lo.data(), hi.data(), start.data(), GA_LOCAL_HILL,
                          step, score, &t, nullptr) == GA_PSO_INVALID && !s);
  o.use_target = 1;
  o.target = NAN;
  CHECK(ga_local_create(&s, 2, lo.data(), hi.data(), start.data(), GA_LOCAL_SIMPLEX,
                        0.1, score, &t, &o) == GA_PSO_INVALID && !s);
  o.target = 9.25;
  o.progress = record;
  CHECK(ga_local_create(&s, 2, lo.data(), hi.data(), start.data(), GA_LOCAL_SIMPLEX,
                        0.1, score, &t, &o) == GA_PSO_OK && t.points.empty());
  CHECK(ga_local_run(s, 1) == GA_PSO_TARGET && !t.progress);
  CHECK(ga_local_run(s, 1) == GA_PSO_TARGET && t.points.size() == 1);
  ga_local_destroy(s);
  ga_local_destroy(nullptr);
  CHECK(ga_local_run(nullptr, 1) == GA_PSO_INVALID);
  CHECK(ga_pso_refine(nullptr, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_INVALID);
}

int main()
{
  CHECK(!random_isinit());
  arguments();
  for (auto start : {lo, hi}) {
    Trace t;
    ga_local_context *s;
    CHECK(ga_local_create(&s, 2, lo.data(), hi.data(), start.data(), GA_LOCAL_SIMPLEX,
                          0.25, score, &t, nullptr) == GA_PSO_OK);
    CHECK(ga_local_run(s, 3) == GA_PSO_OK && t.points.size() == 3);
    for (size_t i = 1; i <= 2; ++i)
      for (size_t j = 0; j < 2; ++j)
        CHECK(t.points[i][j] > lo[j] && t.points[i][j] < hi[j]);
    ga_local_destroy(s);
  }
  for (auto m : {GA_LOCAL_HILL, GA_LOCAL_SIMPLEX}) {
    stops(m);
    for (auto g : {GA_PSO_BUILTIN, GA_PSO_MT19937}) {
      std::thread a(compare, m, g, false), b(compare, m, g, true);
      a.join();
      b.join();
      unchanged(m, g);
    }
  }
  rebase();
  CHECK(!random_isinit());
  return 0;
}
