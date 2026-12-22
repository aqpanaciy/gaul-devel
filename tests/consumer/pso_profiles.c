/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Black-box checks against the installed library, with no private headers. */
#include <gaul.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "PSO line %d: %s\n", __LINE__, #test); return 1; \
  } } while (0)

typedef struct {
  size_t calls;
  double points[120][3];
} trace;

static double record(const double *x, size_t d, void *data)
{
  trace *t = data;
  if (d > 3 || t->calls >= 120) return NAN;
  memcpy(t->points[t->calls++], x, d*sizeof(*x));
  return x[0];
}

static int profiles(void)
{
  ga_pso_options o;
  ga_pso_context *a, *b;
  ga_pso_result r;
  double lo = 0, hi = 1, x;
  trace first = {0}, second = {0};
  int selected;
  CHECK(ga_pso_defaults(NULL, GA_PSO_CLASSIC) == GA_PSO_INVALID);
  CHECK(ga_pso_defaults(&o, (ga_pso_profile)2) == GA_PSO_INVALID);
  for (selected = 0; selected <= 1; ++selected) {
    memset(&o, 0xff, sizeof(o));
    CHECK(ga_pso_defaults(&o, selected ? GA_PSO_SELECTED : GA_PSO_CLASSIC) == GA_PSO_OK);
    CHECK(o.particles == (selected ? 20u : 40u) && o.inertia == 0.7298);
    CHECK(o.cognitive == (selected ? 2.0 : 1.49618));
    CHECK(o.social == (selected ? 1.0 : 1.49618));
    CHECK(o.velocity_limit == (selected ? 0.5 : 0.2));
    CHECK(!o.seed && o.generator == GA_PSO_BUILTIN && o.direction == GA_PSO_MINIMIZE);
    CHECK(o.boundary == GA_PSO_CLAMP && o.restart == GA_PSO_NO_RESTART);
    CHECK(o.target == 0 && !o.use_target && !o.progress);
  }
  CHECK(ga_pso_defaults(&o, GA_PSO_CLASSIC) == GA_PSO_OK);
  CHECK(ga_pso_create(&a, 1, &lo, &hi, record, &first, NULL) == GA_PSO_OK);
  CHECK(ga_pso_create(&b, 1, &lo, &hi, record, &second, &o) == GA_PSO_OK);
  CHECK(ga_pso_run(a, 120) == GA_PSO_OK && ga_pso_run(b, 120) == GA_PSO_OK);
  CHECK(first.calls == 120 && second.calls == 120);
  CHECK(!memcmp(first.points, second.points, sizeof(first.points)));
  CHECK(ga_pso_get_result(a, &r, &x, 1) == GA_PSO_OK && r.sweeps == 2);
  ga_pso_destroy(a);
  ga_pso_destroy(b);
  return 0;
}

static int parameters(void)
{
  const double bad[] = {-1, NAN, INFINITY, -INFINITY};
  double lo[] = {-1, 0}, hi[] = {1, 1};
  ga_pso_options o, base;
  ga_pso_context *c;
  trace t = {0};
  size_t i;
  CHECK(ga_pso_defaults(&base, GA_PSO_SELECTED) == GA_PSO_OK);
  CHECK(ga_pso_create(NULL, 2, lo, hi, record, &t, &base) == GA_PSO_INVALID);
#define REJECT(dim, lower, upper, fn, status) do { \
    c = (ga_pso_context *)(void *)&t; \
    CHECK(ga_pso_create(&c, dim, lower, upper, fn, &t, &o) == status); \
    CHECK(!c && !t.calls); \
  } while (0)
#define BAD(field, value) do { \
    o = base; o.field = (value); \
    REJECT(2, lo, hi, record, GA_PSO_INVALID); \
  } while (0)
  o = base;
  REJECT(0, lo, hi, record, GA_PSO_INVALID);
  REJECT(2, NULL, hi, record, GA_PSO_INVALID);
  REJECT(2, lo, NULL, record, GA_PSO_INVALID);
  REJECT(2, lo, hi, NULL, GA_PSO_INVALID);
  REJECT(SIZE_MAX/sizeof(double)/4, lo, hi, record, GA_PSO_OVERFLOW);
  o.particles = SIZE_MAX;
  REJECT(2, lo, hi, record, GA_PSO_OVERFLOW);
  BAD(particles, 0);
  BAD(generator, (ga_pso_generator)2);
  BAD(direction, (ga_pso_direction)2);
  BAD(boundary, (ga_pso_boundary)2);
  BAD(restart, (ga_pso_restart)4);
  BAD(use_target, 2);
  BAD(use_target, -1);
  BAD(velocity_limit, 0);
  BAD(velocity_limit, nextafter(1.0, 2.0));
  for (i = 0; i < sizeof(bad)/sizeof(*bad); ++i) {
    BAD(velocity_limit, bad[i]);
    BAD(inertia, bad[i]);
    BAD(cognitive, bad[i]);
    BAD(social, bad[i]);
    if (isfinite(bad[i])) continue;
    o = base;
    o.use_target = 1;
    o.target = bad[i];
    REJECT(2, lo, hi, record, GA_PSO_INVALID);
    o = base;
    hi[1] = bad[i];
    REJECT(2, lo, hi, record, GA_PSO_INVALID);
    hi[1] = 1;
    lo[1] = bad[i];
    REJECT(2, lo, hi, record, GA_PSO_INVALID);
    lo[1] = 0;
  }
  o = base;
  o.restart = GA_PSO_PARTIAL;
  o.particles = 3;
  REJECT(2, lo, hi, record, GA_PSO_INVALID);
  o.particles = 4;
  o.seed = UINT32_MAX;
  o.target = NAN; /* Disabled. */
  o.inertia = o.cognitive = o.social = 0;
  o.velocity_limit = DBL_MIN;
  CHECK(ga_pso_create(&c, 2, lo, hi, record, &t, &o) == GA_PSO_OK);
  CHECK(ga_pso_run(c, 8) == GA_PSO_OK && t.calls == 8);
  for (i = 0; i < 4; ++i)
    CHECK(!memcmp(t.points[i], t.points[i+4], 2*sizeof(double)));
  ga_pso_destroy(c);
  t.calls = 0;
  lo[1] = hi[1];
  REJECT(2, lo, hi, record, GA_PSO_INVALID);
  lo[1] = 2;
  REJECT(2, lo, hi, record, GA_PSO_INVALID);
  lo[1] = -DBL_MAX;
  hi[1] = DBL_MAX;
  REJECT(2, lo, hi, record, GA_PSO_INVALID);
#undef BAD
#undef REJECT
  return 0;
}

static int boundaries(ga_pso_boundary policy)
{
  /* MT19937 seed 0 gives positive initial velocity, seed 2 negative.
   * Inertia forces saturation. With no attraction the following point
   * distinguishes a reversed velocity from one that was merely clipped. */
  const double start[] = {0.54881350392732475, 0.43599490214200376};
  ga_pso_context *c;
  ga_pso_options o;
  ga_pso_result r;
  double lo = 0, hi = 1, x;
  int lower;
  CHECK(ga_pso_defaults(&o, GA_PSO_CLASSIC) == GA_PSO_OK);
  o.generator = GA_PSO_MT19937;
  o.boundary = policy;
  o.particles = 1;
  o.inertia = 100;
  o.social = o.cognitive = 0;
  for (lower = 0; lower <= 1; ++lower) {
    double edge = lower ? 0 : 1;
    double sign = lower ? -1 : 1;
    trace t = {0};
    o.seed = lower ? 2 : 0;
    o.direction = lower ? GA_PSO_MINIMIZE : GA_PSO_MAXIMIZE;
    o.velocity_limit = 1;
    CHECK(ga_pso_create(&c, 1, &lo, &hi, record, &t, &o) == GA_PSO_OK);
    CHECK(ga_pso_run(c, 3) == GA_PSO_OK && t.calls == 3);
    CHECK(t.points[0][0] == start[lower]);
    if (policy == GA_PSO_CLAMP) {
      CHECK(t.points[1][0] == edge && t.points[2][0] == edge);
    } else {
      CHECK(fabs(t.points[1][0]-(1-start[lower])) <= DBL_EPSILON);
      CHECK(fabs(t.points[2][0]-start[lower]) <= DBL_EPSILON);
    }
    CHECK(ga_pso_get_result(c, &r, &x, 1) == GA_PSO_OK);
    CHECK(x == (policy == GA_PSO_CLAMP ? edge : start[lower]));
    ga_pso_destroy(c);

    /* With a full-width cap either direction reaches the same reflected
     * point. A shorter step makes a missed velocity reversal visible. */
    t.calls = 0;
    o.velocity_limit = 0.625;
    CHECK(ga_pso_create(&c, 1, &lo, &hi, record, &t, &o) == GA_PSO_OK);
    CHECK(ga_pso_run(c, 3) == GA_PSO_OK && t.calls == 3);
    if (policy == GA_PSO_REFLECT) {
      double reflected = 2*edge-(start[lower]+sign*0.625);
      CHECK(fabs(t.points[1][0]-reflected) <= DBL_EPSILON);
      CHECK(fabs(t.points[2][0]-(reflected-sign*0.625)) <= DBL_EPSILON);
    } else {
      CHECK(t.points[1][0] == edge && t.points[2][0] == edge);
    }
    ga_pso_destroy(c);

    /* A step exactly to the endpoint preserves velocity. The following
     * outward step overshoots, so only Reflect brings it back inside. */
    t.calls = 0;
    o.velocity_limit = fabs(edge-start[lower]);
    CHECK(ga_pso_create(&c, 1, &lo, &hi, record, &t, &o) == GA_PSO_OK);
    CHECK(ga_pso_run(c, 3) == GA_PSO_OK && t.points[1][0] == edge);
    CHECK(fabs(t.points[2][0]-(policy == GA_PSO_CLAMP ? edge : start[lower])) <= DBL_EPSILON);
    ga_pso_destroy(c);
  }
  return 0;
}

/* With the initial point still best, attraction pulls back from the
 * wall only if an overshoot removed the outward velocity. An exact
 * landing must retain it until the next movement. */
static int clamp_velocity(void)
{
  const double lo = 0, hi = 1, start = 0.54881350392732475;
  ga_pso_options o;
  ga_pso_context *c;
  int exact;
  CHECK(ga_pso_defaults(&o, GA_PSO_CLASSIC) == GA_PSO_OK);
  o.generator = GA_PSO_MT19937;
  o.particles = 1;
  o.inertia = 100;
  o.cognitive = 1;
  o.social = 0;
  for (exact = 0; exact <= 1; ++exact) {
    trace t = {0};
    o.velocity_limit = exact ? 1-start : 1;
    CHECK(ga_pso_create(&c, 1, &lo, &hi, record, &t, &o) == GA_PSO_OK);
    CHECK(ga_pso_run(c, 3) == GA_PSO_OK && t.points[1][0] == hi);
    if (exact) CHECK(t.points[2][0] == hi);
    else CHECK(t.points[2][0] > start && t.points[2][0] < hi);
    ga_pso_destroy(c);
  }
  return 0;
}

static int axes(void)
{
  double lo[] = {-10, 4, 100}, hi[] = {-2, 4.5, 116};
  ga_pso_options o;
  ga_pso_context *c;
  trace t = {0};
  CHECK(ga_pso_defaults(&o, GA_PSO_SELECTED) == GA_PSO_OK);
  o.generator = GA_PSO_MT19937;
  o.particles = 1;
  o.inertia = 100;
  o.velocity_limit = 0.125;
  o.social = o.cognitive = 0;
  CHECK(ga_pso_create(&c, 3, lo, hi, record, &t, &o) == GA_PSO_OK);
  memset(&o, 0, sizeof(o));
  memset(lo, 0, sizeof(lo));
  memset(hi, 0, sizeof(hi));
  CHECK(ga_pso_run(c, 2) == GA_PSO_OK && t.calls == 2);
  CHECK(t.points[0][0] >= -10 && t.points[0][0] <= -2);
  CHECK(t.points[0][1] >= 4 && t.points[0][1] <= 4.5);
  CHECK(t.points[0][2] >= 100 && t.points[0][2] <= 116);
  CHECK(t.points[1][0] == t.points[0][0]+1);
  CHECK(t.points[1][1] == t.points[0][1]-0.0625);
  CHECK(t.points[1][2] == t.points[0][2]+2);
  ga_pso_destroy(c);
  return 0;
}

static int numeric(void)
{
  double lo = -50, hi = 50, x;
  ga_pso_context *c;
  ga_pso_options o;
  ga_pso_result r;
  trace t = {0};
  CHECK(ga_pso_defaults(&o, GA_PSO_SELECTED) == GA_PSO_OK);
  o.particles = 1;
  o.generator = GA_PSO_MT19937;
  o.inertia = DBL_MAX;
  CHECK(ga_pso_create(&c, 1, &lo, &hi, record, &t, &o) == GA_PSO_OK);
  CHECK(ga_pso_run(c, 2) == GA_PSO_NUMERIC_ERROR && t.calls == 1);
  CHECK(ga_pso_step(c) == GA_PSO_NUMERIC_ERROR && t.calls == 1);
  CHECK(ga_pso_get_result(c, &r, &x, 1) == GA_PSO_OK);
  CHECK(x == t.points[0][0] && r.evaluations == 1 && r.sweeps == 0);
  ga_pso_destroy(c);
  return 0;
}

int main(void)
{
  CHECK(!profiles());
  CHECK(!parameters());
  CHECK(!boundaries(GA_PSO_CLAMP));
  CHECK(!boundaries(GA_PSO_REFLECT));
  CHECK(!clamp_velocity());
  CHECK(!axes());
  CHECK(!numeric());
  return 0;
}
