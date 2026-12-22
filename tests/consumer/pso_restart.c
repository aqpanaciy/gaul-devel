/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Script scores by evaluation slot to isolate the public restart contract. */
#include <gaul.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "PSO restart line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

enum { MAX_N = 11, WINDOW = 100 };
typedef struct {
  size_t n, calls, change, stop;
  double initial, later, sign;
  int ranked;
  double x[MAX_N][2], saved[MAX_N], first;
} fixture;

static double score(const double *x, size_t d, void *data)
{
  fixture *f = data;
  size_t i = f->calls % f->n, sweep = f->calls / f->n;
  size_t j;
  for (j = 0; j < d; ++j) f->x[i][j] = x[j];
  if (!f->calls) f->first = x[0];
  ++f->calls;
  if (sweep == WINDOW+1) f->saved[i] = x[0];
  if (f->stop == f->calls) return f->sign * -100;
  if (f->ranked) {
    /* Slots 3, 6 and 7 tie for worst. Current scores on sweep 100
     * put the worst scores elsewhere. Personal records must win. */
    if (i == 0) return 0;
    if (sweep == WINDOW) return f->sign*(200.0-i);
    if (sweep > WINDOW) return f->sign*300;
    return f->sign*((i == 3 || i == 6 || i == 7 ? 80.0 : 20.0)-sweep*0.01);
  }
  return f->change && f->calls >= f->change ? f->later : f->initial;
}

static ga_pso_options preset(size_t n, ga_pso_direction direction)
{
  ga_pso_options o;
  CHECK(ga_pso_defaults(&o, GA_PSO_SELECTED) == GA_PSO_OK);
  o.generator = GA_PSO_MT19937;
  o.restart = GA_PSO_PARTIAL;
  o.direction = direction;
  o.particles = n;
  o.inertia = o.cognitive = 0;
  o.social = o.velocity_limit = 1;
  return o;
}

static ga_pso_context *start(fixture *f, const ga_pso_options *o, size_t d)
{
  const double lo[] = {0, -256}, hi[] = {1, 768};
  ga_pso_context *c = NULL;
  f->n = o->particles;
  f->sign = o->direction == GA_PSO_MINIMIZE ? 1 : -1;
  CHECK(ga_pso_create(&c, d, lo, hi, score, f, o) == GA_PSO_OK);
  return c;
}

static ga_pso_result result(ga_pso_context *c, const fixture *f)
{
  ga_pso_result r;
  double point[2];
  CHECK(ga_pso_get_result(c, &r, point, 2) == GA_PSO_OK);
  CHECK(r.evaluations == f->calls && r.sweeps == f->calls/f->n-1);
  if (r.best_evaluation == 1) CHECK(point[0] == f->first);
  return r;
}

static void progress_gate(ga_pso_direction direction, double before, double after,
                          int expected)
{
  ga_pso_options o = preset(8, direction);
  fixture f = {0};
  ga_pso_context *c = start(&f, &o, 1);
  ga_pso_result r;
  f.initial = before;
  f.later = after;
  f.change = (WINDOW+1)*f.n; /* last evaluation of the window */
  CHECK(ga_pso_run(c, f.change-1) == GA_PSO_OK);
  CHECK(result(c, &f).restarts == 0);
  CHECK(ga_pso_step(c) == GA_PSO_OK);
  r = result(c, &f);
  CHECK(!r.restarts && !r.replacements && r.best_value == after);
  CHECK(ga_pso_step(c) == GA_PSO_OK);
  r = result(c, &f);
  CHECK(r.restarts == (uint64_t)expected && r.replacements == 2*r.restarts);
  /* The second window must use the first window's final score. */
  CHECK(ga_pso_run(c, WINDOW*f.n) == GA_PSO_OK);
  r = result(c, &f);
  CHECK(r.restarts == (uint64_t)expected+1 && r.replacements == 2*r.restarts);
  ga_pso_destroy(c);
}

static void spread_gate(double social, int collapsed, int enabled)
{
  ga_pso_options o = preset(8, GA_PSO_MINIMIZE);
  fixture f = {0};
  size_t i, j;
  double sum = 0;
  ga_pso_context *c;
  o.social = social;
  if (!enabled) o.restart = GA_PSO_NO_RESTART;
  c = start(&f, &o, 2);
  CHECK(ga_pso_run(c, (WINDOW+1)*f.n) == GA_PSO_OK);
  /* Compute RMS from the callback positions in physical units first.
   * The second axis spans 1024 times the width of the first. */
  for (j = 0; j < 2; ++j) {
    double mean = 0;
    for (i = 0; i < f.n; ++i) mean += f.x[i][j]/f.n;
    for (i = 0; i < f.n; ++i) {
      double delta = (f.x[i][j]-mean)/(j ? 1024 : 1);
      sum += delta*delta;
    }
  }
  sum = sqrt(sum/(2*f.n));
  CHECK(sum > 0.00099 && sum < 0.00101 && (sum < 0.001) == collapsed);
  CHECK(ga_pso_step(c) == GA_PSO_OK);
  CHECK(result(c, &f).restarts == (uint64_t)(collapsed && enabled));
  ga_pso_destroy(c);
}

/* At 2^52 adjacent doubles are one unit apart. This seed leaves two
 * particles at each of the first two representable coordinates. The
 * physical RMS is exactly 0.5, or 0.001 of the 500-unit interval. */
static void spread_equal(void)
{
  const double lo = 4503599627370496.0, hi = lo+500;
  ga_pso_options o = preset(4, GA_PSO_MINIMIZE);
  ga_pso_context *c = NULL;
  fixture f = {0};
  f.n = o.particles;
  o.seed = 1146;
  o.social = 0.501;
  CHECK(ga_pso_create(&c, 1, &lo, &hi, score, &f, &o) == GA_PSO_OK);
  CHECK(ga_pso_run(c, (WINDOW+1)*f.n) == GA_PSO_OK);
  CHECK(f.x[0][0] == lo && f.x[1][0] == lo);
  CHECK(f.x[2][0] == lo+1 && f.x[3][0] == lo+1);
  CHECK(ga_pso_step(c) == GA_PSO_OK);
  CHECK(!result(c, &f).restarts);
  ga_pso_destroy(c);
}

static double draw(ga_mt19937 *mt)
{
  double u;
  if (!mt) return random_rand()/4294967296.0;
  CHECK(ga_mt19937_uniform(mt, &u));
  return u;
}

static void slots(ga_pso_direction direction, ga_pso_generator generator, int ranked)
{
  ga_pso_options o = preset(MAX_N, direction);
  fixture f = {0};
  ga_pso_context *c;
  ga_pso_result r;
  ga_mt19937 *mt = NULL;
  size_t i, base = (WINDOW+1)*o.particles;
  double velocities[MAX_N] = {0};
  size_t first = ranked ? 3 : 1, second = ranked ? 6 : 2;
  o.generator = generator;
  o.seed = 1234;
  o.inertia = 0.1;
  o.cognitive = ranked ? 1 : 0;
  f.ranked = ranked;
  c = start(&f, &o, 1);
  if (generator == GA_PSO_MT19937) {
    mt = ga_mt19937_create(o.seed);
    CHECK(mt);
  } else random_seed(o.seed);
  CHECK(ga_pso_run(c, base) == GA_PSO_OK);
  CHECK(!result(c, &f).restarts);
  /* Initial position and velocity, then two draws per movement. */
  for (i = 0; i < 2*base; ++i) draw(mt);
  for (i = 0; i < f.n; ++i) {
    double position = draw(mt);
    velocities[i] = 0.2*(2*draw(mt)-1);
    CHECK(ga_pso_run(c, 1) == GA_PSO_OK);
    r = result(c, &f);
    CHECK(f.calls == base+i+1 && r.best_evaluation == 1);
    CHECK(r.restarts == (uint64_t)(i >= first));
    CHECK(r.replacements == (uint64_t)(i >= first)+(i >= second));
    if (i == first || i == second) CHECK(f.saved[i] == position);
    else CHECK(fabs(f.saved[i]-f.first) < 1e-10);
  }
  CHECK(ga_pso_step(c) == GA_PSO_OK);
  for (i = 0; i < f.n; ++i) {
    double social;
    draw(mt);
    social = draw(mt);
    if (i == first || i == second) {
      /* Old personal records must be gone even for worse replacements. */
      double next = f.saved[i]+(o.inertia*velocities[i]+social*(f.first-f.saved[i]));
      CHECK(fabs(f.x[i][0]-fmin(1, fmax(0, next))) <= 8*DBL_EPSILON);
    }
  }
  CHECK(result(c, &f).replacements == 2);
  ga_mt19937_destroy(mt);
  ga_pso_destroy(c);
}

static void improvement_during_restart(int stop)
{
  ga_pso_options o = preset(8, GA_PSO_MINIMIZE);
  fixture f = {0};
  ga_pso_context *c;
  ga_pso_result r;
  f.stop = (WINDOW+1)*o.particles+2;
  o.use_target = stop;
  o.target = -100;
  c = start(&f, &o, 1);
  if (stop) {
    CHECK(ga_pso_run(c, f.stop+10) == GA_PSO_TARGET);
    CHECK(ga_pso_step(c) == GA_PSO_TARGET && f.calls == f.stop);
  } else CHECK(ga_pso_run(c, f.stop) == GA_PSO_OK);
  r = result(c, &f);
  CHECK(r.first_hit == (stop ? f.stop : 0) && r.best_evaluation == f.stop);
  CHECK(r.restarts == 1 && r.replacements == 1 && r.sweeps == WINDOW);
  if (!stop) {
    /* The first replacement improves the reported best immediately,
     * but the final particle must not follow it until the next sweep. */
    CHECK(ga_pso_step(c) == GA_PSO_OK);
    r = result(c, &f);
    CHECK(r.replacements == 2 && r.best_value == -100);
    CHECK(fabs(f.saved[7]-f.first) < 1e-10);
    CHECK(ga_pso_step(c) == GA_PSO_OK);
    CHECK(fabs(f.x[7][0]-f.first) > 1e-6);
  }
  ga_pso_destroy(c);
}

typedef struct {
  double points[32][2];
  unsigned calls, cancel, improve, fail;
  double sign;
} trace;

static double scripted(const double *x, size_t d, void *data)
{
  trace *t = data;
  unsigned i = t->calls++;
  CHECK(i < 32 && d == 2 && x[0] >= 0 && x[0] <= 1 && x[1] >= -9 && x[1] <= -3);
  t->points[i][0] = x[0];
  t->points[i][1] = x[1];
  if (t->calls == t->fail) return NAN;
  return t->sign*(t->calls == t->improve ? 7 : 10);
}

static int on_score(const ga_pso_result *r, void *data)
{
  trace *t = data;
  CHECK(r->evaluations == t->calls);
  return t->calls != t->cancel;
}

static ga_pso_context *create_full(trace *t, ga_pso_options o)
{
  const double lo[] = {0, -9}, hi[] = {1, -3};
  ga_pso_context *c;
  uint64_t probes = o.restart == GA_PSO_JUMP ? 5 : 0;
  t->sign = o.direction == GA_PSO_MINIMIZE ? 1 : -1;
  o.progress = on_score;
  CHECK(ga_pso_create(&c, 2, lo, hi, scripted, t, &o) == GA_PSO_OK);
  CHECK(ga_pso_set_restart_limits(c, 0, 0, probes) == GA_PSO_INVALID);
  CHECK(ga_pso_set_restart_limits(c, 4, NAN, probes) == GA_PSO_INVALID);
  CHECK(ga_pso_set_restart_limits(c, 4, 1, probes) == GA_PSO_INVALID);
  CHECK(ga_pso_set_restart_limits(c, 4, 0, !probes) == GA_PSO_INVALID);
  CHECK(ga_pso_set_restart_limits(c, 4, 0, probes) == GA_PSO_OK);
  return c;
}

static void full_pass(ga_pso_options o, int improve)
{
  trace a = {0}, b = {0};
  ga_pso_context *x, *y;
  ga_pso_result r;
  double point[2];
  unsigned i, j, count = o.restart == GA_PSO_JUMP ? 5 : 0;
  uint64_t attempted, accepted;
  a.improve = b.improve = improve && count ? 9 : 0;
  b.cancel = 10;
  x = create_full(&a, o);
  y = create_full(&b, o);
  CHECK(ga_pso_run(x, 12+count) == GA_PSO_OK);
  CHECK(ga_pso_run(y, 8) == GA_PSO_OK);
  CHECK(ga_pso_set_restart_limits(y, 4, 0, count) == GA_PSO_INVALID);
  CHECK(ga_pso_run(y, 0) == GA_PSO_OK);
  CHECK(ga_pso_step(y) == GA_PSO_CANCELLED && b.calls == 10);
  CHECK(ga_pso_refine(y, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_INVALID);
  CHECK(ga_pso_get_jump_counts(y, &attempted, &accepted) == GA_PSO_OK);
  CHECK(attempted == (count ? 2 : 0) && accepted == (b.improve != 0));
  for (i = 2; i < count; ++i) CHECK(ga_pso_run(y, 1) == GA_PSO_OK);
  CHECK(ga_pso_step(y) == GA_PSO_OK && b.calls == 12+count);
  CHECK(ga_pso_get_result(y, &r, point, 2) == GA_PSO_OK);
  CHECK(r.restarts == 1 && r.replacements == 3 && r.sweeps == 1);
  CHECK(r.best_evaluation == (b.improve ? 9 : 1));
  CHECK(ga_pso_get_jump_counts(y, &attempted, &accepted) == GA_PSO_OK);
  CHECK(attempted == count && accepted == (b.improve != 0));
  for (i = 0; i < count; ++i) {
    unsigned base = i && b.improve ? 8 : 0;
    CHECK(b.points[8+i][1-i%2] == b.points[base][1-i%2]);
    CHECK(b.points[8+i][i%2] != b.points[base][i%2]);
  }
  for (j = 0; j < 2; ++j) CHECK(b.points[8+count][j] == point[j]);
  CHECK(ga_pso_step(x) == GA_PSO_OK && ga_pso_step(y) == GA_PSO_OK);
  CHECK(a.calls == b.calls && a.calls == 16+count);
  for (i = 0; i < a.calls; ++i)
    for (j = 0; j < 2; ++j) CHECK(a.points[i][j] == b.points[i][j]);
  ga_pso_destroy(x);
  ga_pso_destroy(y);
}

static void refine_before_restart(void)
{
  ga_pso_options o = preset(4, GA_PSO_MINIMIZE);
  ga_pso_context *c;
  ga_pso_result r;
  double point[2];
  trace t = {0};
  o.restart = GA_PSO_JUMP;
  t.improve = 9;
  c = create_full(&t, o);
  CHECK(ga_pso_run(c, 8) == GA_PSO_OK);
  CHECK(ga_pso_refine(c, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_OK);
  CHECK(ga_pso_step(c) == GA_PSO_OK && t.calls == 13);
  CHECK(ga_pso_get_result(c, &r, point, 2) == GA_PSO_OK && !r.restarts);
  CHECK(ga_pso_run(c, 5) == GA_PSO_OK && t.calls == 18);
  CHECK(ga_pso_refine(c, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_INVALID);
  CHECK(ga_pso_step(c) == GA_PSO_OK && t.calls == 22);
  CHECK(ga_pso_get_result(c, &r, point, 2) == GA_PSO_OK && r.restarts == 1);
  CHECK(t.points[18][0] == t.points[8][0] && t.points[18][1] == t.points[8][1]);
  CHECK(ga_pso_refine(c, GA_LOCAL_HILL, 0.1, 1) == GA_PSO_OK);
  CHECK(t.points[22][0] == point[0] && t.points[22][1] == point[1]+0.1);
  ga_pso_destroy(c);
}

static void jump_stops(void)
{
  ga_pso_options o = preset(4, GA_PSO_MINIMIZE);
  ga_pso_context *c;
  ga_pso_result r;
  double point[2];
  int i;
  o.restart = GA_PSO_JUMP;
  o.use_target = 1;
  o.target = 7;
  for (i = 0; i < 2; ++i) {
    trace t = {0};
    ga_pso_status stop = i ? GA_PSO_TARGET : GA_PSO_BAD_SCORE;
    t.improve = t.cancel = 11;
    t.fail = i ? 0 : 11;
    c = create_full(&t, o);
    CHECK(ga_pso_run(c, 20) == stop && ga_pso_step(c) == stop && t.calls == 11);
    CHECK(ga_pso_get_result(c, &r, point, 2) == GA_PSO_OK);
    CHECK(r.evaluations == 11 && r.first_hit == (i ? 11 : 0));
    CHECK(r.best_evaluation == (i ? 11 : 1) && r.replacements == 0);
    ga_pso_destroy(c);
  }
  for (i = 0; i < 2; ++i) {
    trace t = {0};
    o.use_target = 0;
    t.improve = 8;
    c = create_full(&t, o);
    CHECK(ga_pso_set_restart_limits(c, 4, i ? 0.3 : 0.29, 5) == GA_PSO_OK);
    CHECK(ga_pso_run(c, 9) == GA_PSO_OK);
    CHECK(ga_pso_get_result(c, &r, point, 2) == GA_PSO_OK);
    CHECK(r.restarts == (uint64_t)i);
    ga_pso_destroy(c);
  }
}

int main(void)
{
  int i, j;
  for (i = 0; i < 2; ++i) {
    ga_pso_direction direction = i ? GA_PSO_MAXIMIZE : GA_PSO_MINIMIZE;
    double sign = i ? 1 : -1;
    progress_gate(direction, 0, 0, 1);
    progress_gate(direction, 0, sign*DBL_MIN, 0);
    for (j = -1; j <= 1; j += 2) {
      double before = j*10000.0, edge = before+sign;
      progress_gate(direction, before, edge, 1);
      progress_gate(direction, before, nextafter(edge, before), 1);
      progress_gate(direction, before, nextafter(edge, edge+sign), 0);
    }
    for (j = 0; j < 2; ++j) {
      slots(direction, GA_PSO_BUILTIN, j);
      slots(direction, GA_PSO_MT19937, j);
    }
  }
  jump_stops();
  refine_before_restart();
  for (i = 0; i < 16; ++i) {
    ga_pso_options o = preset(4, i & 1 ? GA_PSO_MAXIMIZE : GA_PSO_MINIMIZE);
    o.restart = i & 2 ? GA_PSO_ELITE : GA_PSO_JUMP;
    o.generator = i & 4 ? GA_PSO_MT19937 : GA_PSO_BUILTIN;
    o.boundary = i & 8 ? GA_PSO_REFLECT : GA_PSO_CLAMP;
    full_pass(o, 0);
    full_pass(o, 1);
  }
  spread_equal();
  spread_gate(0.1089, 0, 1);
  spread_gate(0.1090, 1, 1);
  spread_gate(0.1090, 1, 0);
  improvement_during_restart(0);
  improvement_during_restart(1);
  return 0;
}
