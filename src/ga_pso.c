/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Synchronous global-best particle swarm. See docs/pso-api.md. */
#include "gaul.h"
#include "ga_local_internal.h"
#include "random_stream.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct ga_pso_context {
  ga_pso_options opt;
  ga_pso_objective objective;
  void *userdata;
  ga_pso_result result;
  ga_pso_status terminal;
  size_t dim, cursor;
  int initial, replacing;
  random_state builtin;
  ga_mt19937 *mt;
  double *lo, *hi, *best, *guide;
  double *x, *v, *personal, *scores;
  unsigned char *reset;
  double previous;
  ga_local_context *local;
  uint64_t stagnation, progress_at, probes, remaining, attempted, accepted;
  double reference, relative_gain;
  int refreshing;
};

GAULFUNC ga_pso_status ga_pso_defaults(ga_pso_options *options, ga_pso_profile profile)
{
  ga_pso_options opt = {0};
  if (!options || (profile != GA_PSO_CLASSIC && profile != GA_PSO_SELECTED))
    return GA_PSO_INVALID;
  opt.particles = profile == GA_PSO_CLASSIC ? 40 : 20;
  opt.inertia = 0.7298;
  opt.cognitive = profile == GA_PSO_CLASSIC ? 1.49618 : 2.0;
  opt.social = profile == GA_PSO_CLASSIC ? 1.49618 : 1.0;
  opt.velocity_limit = profile == GA_PSO_CLASSIC ? 0.2 : 0.5;
  *options = opt;
  return GA_PSO_OK;
}

static int valid_options(const ga_pso_options *o)
{
  return o->particles && isfinite(o->inertia) && o->inertia >= 0 &&
    isfinite(o->cognitive) && o->cognitive >= 0 &&
    isfinite(o->social) && o->social >= 0 &&
    o->velocity_limit > 0 && o->velocity_limit <= 1 &&
    (!o->use_target || (o->use_target == 1 && isfinite(o->target))) &&
    (o->direction == GA_PSO_MINIMIZE || o->direction == GA_PSO_MAXIMIZE) &&
    (o->generator == GA_PSO_BUILTIN || o->generator == GA_PSO_MT19937) &&
    (o->boundary == GA_PSO_CLAMP || o->boundary == GA_PSO_REFLECT) &&
    (o->restart == GA_PSO_NO_RESTART ||
     (o->restart == GA_PSO_PARTIAL && o->particles >= 4) ||
     ((o->restart == GA_PSO_ELITE || o->restart == GA_PSO_JUMP) && o->particles >= 2));
}

static double uniform(ga_pso_context *c)
{
  double u;
  if (!c->mt) return gaul_stream_next(&c->builtin) / 4294967296.0;
  ga_mt19937_uniform(c->mt, &u);
  return u;
}

static double position(double lo, double hi, double u)
{
  /* Preserve the study's rounding order for symmetric intervals. */
  double x = lo == -hi ? hi*(2*u-1) : lo+(hi-lo)*u;
  return x > hi ? hi : x;
}

GAULFUNC void ga_pso_destroy(ga_pso_context *c)
{
  if (!c) return;
  ga_local_destroy(c->local);
  ga_mt19937_destroy(c->mt);
  free(c->reset);
  free(c->lo);
  free(c);
}

GAULFUNC ga_pso_status ga_pso_create(ga_pso_context **out, size_t d,
                                     const double *lo, const double *hi,
                                     ga_pso_objective objective, void *userdata,
                                     const ga_pso_options *options)
{
  ga_pso_options opt;
  ga_pso_context *c;
  size_t i, n, cells, capacity = SIZE_MAX / sizeof(double);
  if (!out) return GA_PSO_INVALID;
  *out = NULL;
  if (!d || !lo || !hi || !objective) return GA_PSO_INVALID;
  if (options) opt = *options;
  else ga_pso_defaults(&opt, GA_PSO_CLASSIC);
  if (!valid_options(&opt)) return GA_PSO_INVALID;
  n = opt.particles;
  /* Four axis vectors, three particle matrices and one score per particle. */
  if (n > capacity || d > (capacity-n)/4 || n > (capacity-n-4*d)/3/d)
    return GA_PSO_OVERFLOW;
  cells = n*d;
  for (i = 0; i < d; ++i)
    if (!(lo[i] < hi[i]) || !isfinite(hi[i]-lo[i])) return GA_PSO_INVALID;

  c = calloc(1, sizeof(*c));
  if (!c) return GA_PSO_NO_MEMORY;
  c->lo = malloc((4*d+3*cells+n)*sizeof(double));
  c->reset = calloc(n, sizeof(*c->reset));
  if (opt.generator == GA_PSO_MT19937) c->mt = ga_mt19937_create(opt.seed);
  else gaul_stream_seed(&c->builtin, opt.seed);
  if (!c->lo || !c->reset || (opt.generator == GA_PSO_MT19937 && !c->mt)) {
    ga_pso_destroy(c);
    return GA_PSO_NO_MEMORY;
  }
  c->opt = opt;
  c->stagnation = 10000;
  c->relative_gain = 1e-6;
  c->probes = opt.restart == GA_PSO_JUMP ? 2000 : 0;
  c->objective = objective;
  c->userdata = userdata;
  c->dim = d;
  c->initial = 1;
  c->hi = c->lo+d;
  c->best = c->hi+d;
  c->guide = c->best+d;
  c->x = c->guide+d;
  c->v = c->x+cells;
  c->personal = c->v+cells;
  c->scores = c->personal+cells;
  memcpy(c->lo, lo, d*sizeof(double));
  memcpy(c->hi, hi, d*sizeof(double));
  for (i = 0; i < cells; ++i)
    c->x[i] = position(lo[i%d], hi[i%d], uniform(c));
  for (i = 0; i < cells; ++i)
    c->v[i] = 0.2*(hi[i%d]-lo[i%d])*(2*uniform(c)-1);
  *out = c;
  return GA_PSO_OK;
}

static int better(const ga_pso_context *c, double a, double b)
{
  return c->opt.direction == GA_PSO_MINIMIZE ? a < b : a > b;
}

/* Called only between sweeps. */
static void plan_restart(ga_pso_context *c)
{
  size_t i, j, k, elite = 0, d = c->dim, n = c->opt.particles;
  double sum = 0, before = c->previous;
  c->previous = c->result.best_value;
  if (fabs(before-c->previous) > 0.0001*fabs(before)) return;
  for (j = 0; j < d; ++j) {
    double width = c->hi[j]-c->lo[j], mean = 0;
    for (i = 0; i < n; ++i) mean += (c->x[i*d+j]-c->lo[j])/width;
    mean /= n;
    for (i = 0; i < n; ++i) {
      double delta = (c->x[i*d+j]-c->lo[j])/width-mean;
      sum += delta*delta;
    }
  }
  if (sqrt(sum/(n*d)) >= 0.001) return;
  for (i = 1; i < n; ++i)
    if (better(c, c->scores[i], c->scores[elite])) elite = i;
  for (k = 0; k < n/4; ++k) {
    size_t worst = n;
    for (i = 0; i < n; ++i)
      if (i != elite && !c->reset[i] &&
          (worst == n || better(c, c->scores[worst], c->scores[i]))) worst = i;
    c->reset[worst] = 1;
  }
}

static int move_particle(ga_pso_context *c, size_t i)
{
  size_t j;
  const ga_pso_options *o = &c->opt;
  for (j = 0; j < c->dim; ++j) {
    size_t k = i*c->dim+j;
    double lo = c->lo[j], hi = c->hi[j], width = hi-lo;
    double r1 = uniform(c), r2 = uniform(c);
    double x = c->x[k], cap = o->velocity_limit*width;
    double v, next;
    if (c->reset[i]) {
      c->x[k] = position(lo, hi, r1);
      c->v[k] = 0.2*width*(2*r2-1);
      continue;
    }
    v = o->inertia*c->v[k] + o->cognitive*r1*(c->personal[k]-x)
                           + o->social*r2*(c->guide[j]-x);
    if (!isfinite(v)) return 0;
    v = v < -cap ? -cap : v > cap ? cap : v;
    next = x+v;
    if (!isfinite(next)) return 0;
    if (next < lo || next > hi) {
      double edge = next < lo ? lo : hi;
      if (o->boundary == GA_PSO_CLAMP) {
        next = edge;
        v = 0;
      } else {
        next = edge+(edge-next);
        v = -v;
        if (!isfinite(next)) return 0;
      }
    }
    c->x[k] = next < lo ? lo : next > hi ? hi : next;
    c->v[k] = v;
  }
  return 1;
}

static int full_restart(const ga_pso_context *c)
{
  return c->opt.restart == GA_PSO_ELITE || c->opt.restart == GA_PSO_JUMP;
}

GAULFUNC ga_pso_status ga_pso_set_restart_limits(ga_pso_context *c,
                                                 uint64_t stagnation,
                                                 double relative_gain,
                                                 uint64_t probes)
{
  if (!c || !full_restart(c) || c->result.evaluations || !stagnation ||
      !isfinite(relative_gain) || relative_gain < 0 || relative_gain >= 1 ||
      (c->opt.restart == GA_PSO_JUMP ? !probes : probes != 0))
    return GA_PSO_INVALID;
  c->stagnation = stagnation;
  c->relative_gain = relative_gain;
  c->probes = probes;
  return GA_PSO_OK;
}

GAULFUNC ga_pso_status ga_pso_get_jump_counts(const ga_pso_context *c,
                                              uint64_t *probes, uint64_t *accepted)
{
  if (!c || !probes || !accepted || probes == accepted) return GA_PSO_INVALID;
  *probes = c->attempted;
  *accepted = c->accepted;
  return GA_PSO_OK;
}

/* Check only when starting a pass. A local search may have improved
 * the record since the last completed sweep. */
static void check_stagnation(ga_pso_context *c)
{
  ga_pso_result *r = &c->result;
  if (fabs(c->reference-r->best_value) > c->relative_gain*fabs(c->reference)) {
    c->reference = r->best_value;
    c->progress_at = r->best_evaluation;
  }
  if (r->evaluations-c->progress_at < c->stagnation) return;
  ga_local_destroy(c->local);
  c->local = NULL;
  c->refreshing = 1;
  c->remaining = c->probes;
  ++r->restarts;
}

/* During a full restart the old swarm is disposable. Slot zero doubles
 * as scratch space until all coordinate trials have been evaluated. */
static void restart_point(ga_pso_context *c, size_t i, double *x)
{
  size_t d = c->dim, j;
  if (!i) memcpy(x, c->best, d*sizeof(double));
  if (c->remaining) {
    j = (size_t)((c->probes-c->remaining)%d);
    x[j] = position(c->lo[j], c->hi[j], uniform(c));
    return;
  }
  for (j = 0; j < d; ++j) {
    if (i) x[j] = position(c->lo[j], c->hi[j], uniform(c));
    c->v[i*d+j] = 0.2*(c->hi[j]-c->lo[j])*(2*uniform(c)-1);
  }
}

static void finish_pass(ga_pso_context *c)
{
  c->cursor = 0;
  c->replacing = 0;
  if (c->initial || c->refreshing) {
    c->initial = c->refreshing = 0;
    c->progress_at = c->result.evaluations;
    c->reference = c->result.best_value;
    c->previous = c->result.best_value;
  } else {
    ++c->result.sweeps;
    if (c->opt.restart == GA_PSO_PARTIAL && c->result.sweeps%100 == 0)
      plan_restart(c);
  }
  memcpy(c->guide, c->best, c->dim*sizeof(double));
}

static ga_pso_status advance_swarm(ga_pso_context *c, uint64_t evaluations, int step)
{
  ga_pso_result *r;
  if (!c) return GA_PSO_INVALID;
  if (c->terminal) return c->terminal;
  r = &c->result;
  while (step || evaluations) {
    int jumping;
    size_t i = c->cursor, d = c->dim;
    double *x = c->x+i*d, value;
    if (r->evaluations == UINT64_MAX) return c->terminal = GA_PSO_OVERFLOW;
    if (!i && !c->initial && !c->refreshing && full_restart(c)) check_stagnation(c);
    jumping = c->remaining != 0;
    if (c->refreshing) restart_point(c, i, x);
    else if (!c->initial && !move_particle(c, i)) return c->terminal = GA_PSO_NUMERIC_ERROR;
    value = c->objective(x, d, c->userdata);
    ++r->evaluations;
    if (!step) --evaluations;
    if (jumping) {
      --c->remaining;
      ++c->attempted;
    } else if (c->refreshing) {
      if (i) ++r->replacements;
    } else if (c->reset[i]) {
      if (!c->replacing) ++r->restarts;
      c->replacing = 1;
      ++r->replacements;
    }
    if (!isfinite(value)) return c->terminal = GA_PSO_BAD_SCORE;
    if (!jumping && (c->initial || c->refreshing || c->reset[i] ||
                     better(c, value, c->scores[i]))) {
      c->scores[i] = value;
      memcpy(c->personal+i*d, x, d*sizeof(double));
    }
    c->reset[i] = 0;
    if (!r->best_evaluation || better(c, value, r->best_value)) {
      if (jumping) ++c->accepted;
      if (c->local) {
        ga_local_destroy(c->local);
        c->local = NULL;
      }
      r->best_value = value;
      r->best_evaluation = r->evaluations;
      memcpy(c->best, x, d*sizeof(double));
    }
    if (!jumping && ++c->cursor == c->opt.particles) finish_pass(c);
    if (c->opt.use_target && !better(c, c->opt.target, r->best_value)) {
      r->first_hit = r->evaluations;
      return c->terminal = GA_PSO_TARGET;
    }
    if (c->opt.progress && !c->opt.progress(r, c->userdata)) return GA_PSO_CANCELLED;
    if (step && !jumping && !c->cursor) break;
  }
  return GA_PSO_OK;
}

GAULFUNC ga_pso_status ga_pso_run(ga_pso_context *c, uint64_t evaluations)
{
  return advance_swarm(c, evaluations, 0);
}

GAULFUNC ga_pso_status ga_pso_step(ga_pso_context *c)
{
  return advance_swarm(c, 0, 1);
}

GAULFUNC ga_pso_status ga_pso_refine(ga_pso_context *c, ga_local_method method,
                                     double step, uint64_t evaluations)
{
  ga_pso_status status;
  if (!c) return GA_PSO_INVALID;
  if (c->terminal) return c->terminal;
  if (c->initial || c->refreshing || c->cursor || (method != GA_LOCAL_HILL && method != GA_LOCAL_SIMPLEX)
      || !isfinite(step) || step <= 0) return GA_PSO_INVALID;
  if (!evaluations) return GA_PSO_OK;
  if (!c->local || c->local->method != method || c->local->step != step) {
    ga_local_context *next;
    ga_local_options o = {0};
    o.direction = c->opt.direction;
    o.generator = c->opt.generator;
    o.seed = c->opt.seed;
    o.progress = c->opt.progress;
    o.use_target = c->opt.use_target;
    o.target = c->opt.target;
    status = ga_local_create(&next, c->dim, c->lo, c->hi, c->best, method, step,
                             c->objective, c->userdata, &o);
    if (status != GA_PSO_OK) return status;
    /* Share the record, never the particle arrays or the swarm RNG. */
    next->result = &c->result;
    next->best = c->best;
    ga_local_destroy(c->local);
    c->local = next;
  }
  status = ga_local_run(c->local, evaluations);
  memcpy(c->guide, c->best, c->dim*sizeof(double));
  if (status != GA_PSO_OK && status != GA_PSO_CANCELLED) c->terminal = status;
  return status;
}

GAULFUNC ga_pso_status ga_pso_get_result(const ga_pso_context *c,
                                         ga_pso_result *result,
                                         double *position_out, size_t capacity)
{
  if (!c || !result || !position_out || capacity < c->dim) return GA_PSO_INVALID;
  if (!c->result.best_evaluation) return GA_PSO_EMPTY;
  *result = c->result;
  memcpy(position_out, c->best, c->dim*sizeof(double));
  return GA_PSO_OK;
}
