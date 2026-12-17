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
  spread_equal();
  spread_gate(0.1089, 0, 1);
  spread_gate(0.1090, 1, 1);
  spread_gate(0.1090, 1, 0);
  improvement_during_restart(0);
  improvement_during_restart(1);
  return 0;
}
