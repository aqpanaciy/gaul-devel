/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Bounded local methods with one objective call per state transition. */
#include "ga_local_internal.h"
#include "random_stream.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

GAULFUNC void ga_local_destroy(ga_local_context *s)
{
  if (!s) return;
  ga_mt19937_destroy(s->mt);
  free(s->vertices);
  free(s->failed);
  free(s->lo);
  free(s);
}

GAULFUNC ga_pso_status ga_local_create(ga_local_context **out, size_t d,
                                       const double *lo, const double *hi,
                                       const double *start, ga_local_method method,
                                       double step, ga_pso_objective objective,
                                       void *userdata, const ga_local_options *options)
{
  ga_local_options o = {0};
  ga_local_context *s;
  size_t i, vectors = 5, capacity = SIZE_MAX/sizeof(double);
  if (!out) return GA_PSO_INVALID;
  *out = NULL;
  if (options) o = *options;
  if (!d || !lo || !hi || !start || !objective || !isfinite(step) || step <= 0 ||
      (method != GA_LOCAL_HILL && method != GA_LOCAL_SIMPLEX) ||
      (o.direction != GA_PSO_MINIMIZE && o.direction != GA_PSO_MAXIMIZE) ||
      (o.generator != GA_PSO_BUILTIN && o.generator != GA_PSO_MT19937) ||
      (o.use_target && (o.use_target != 1 || !isfinite(o.target)))) return GA_PSO_INVALID;
  /* Bounds, best and probe, plus signed steps or two trial vectors
   * and the d+1 vertices. Check before reading caller arrays. */
  if (d > capacity/5) return GA_PSO_OVERFLOW;
  if (method == GA_LOCAL_SIMPLEX) {
    vectors = d+7;
    if (d > capacity/vectors || d+1 > SIZE_MAX/sizeof(local_vertex))
      return GA_PSO_OVERFLOW;
  }
  for (i = 0; i < d; ++i)
    if (!(lo[i] < hi[i]) || !isfinite(hi[i]-lo[i]) ||
        !(lo[i] <= start[i] && start[i] <= hi[i])) return GA_PSO_INVALID;

  s = calloc(1, sizeof(*s));
  if (!s) return GA_PSO_NO_MEMORY;
  s->lo = malloc(vectors*d*sizeof(double));
  if (!s->lo) goto failed;
  s->hi = s->lo+d;
  s->best = s->hi+d;
  s->probe = s->best+d;
  memcpy(s->lo, lo, d*sizeof(double));
  memcpy(s->hi, hi, d*sizeof(double));
  memcpy(s->best, start, d*sizeof(double));
  s->dim = d;
  s->step = step;
  s->method = method;
  s->objective = objective;
  s->userdata = userdata;
  s->opt = o;
  s->result = &s->own;
  if (method == GA_LOCAL_HILL) {
    s->failed = calloc(d, sizeof(*s->failed));
    if (!s->failed) goto failed;
    s->delta = s->probe+d;
    for (i = 0; i < d; ++i) s->delta[i] = step;
  } else {
    s->vertices = malloc((d+1)*sizeof(*s->vertices));
    if (!s->vertices) goto failed;
    s->centroid = s->probe+d;
    s->reflected = s->centroid+d;
    for (i = 0; i <= d; ++i) s->vertices[i].x = s->reflected+(i+1)*d;
    if (o.generator == GA_PSO_MT19937) {
      s->mt = ga_mt19937_create(o.seed);
      if (!s->mt) goto failed;
    } else gaul_stream_seed(&s->builtin, o.seed);
  }
  *out = s;
  return GA_PSO_OK;
failed:
  ga_local_destroy(s);
  return GA_PSO_NO_MEMORY;
}

static int local_better(const ga_local_context *s, double a, double b)
{
  return s->opt.direction == GA_PSO_MINIMIZE ? a < b : a > b;
}

static void begin_search(ga_local_context *s)
{
  if (s->method == GA_LOCAL_HILL) {
    s->phase = LOCAL_AXIS;
    s->index = 1 % s->dim; /* Same first allele as GAUL next ascent. */
  } else {
    s->phase = LOCAL_VERTICES;
    s->index = 1;
    memcpy(s->vertices[0].x, s->best, s->dim*sizeof(double));
    s->vertices[0].value = s->result->best_value;
  }
}

static double local_uniform(ga_local_context *s)
{
  double u;
  if (!s->mt) return gaul_stream_next(&s->builtin)/4294967296.0;
  ga_mt19937_uniform(s->mt, &u);
  return u;
}

static int propose(ga_local_context *s)
{
  size_t j, d = s->dim;
  local_vertex *v = s->vertices;
  for (j = 0; j < d; ++j) {
    double x;
    switch (s->phase) {
    case LOCAL_START:
      x = s->best[j];
      break;
    case LOCAL_AXIS:
      x = s->best[j] + (j == s->index ? s->delta[j] : 0);
      break;
    case LOCAL_VERTICES: {
      /* Avoid clipping half the initial samples onto a boundary start. */
      double start = v[0].x[j];
      double left = fmin(s->step, start-s->lo[j]);
      double right = fmin(s->step, s->hi[j]-start);
      x = start + ((left+right)*local_uniform(s)-left);
      break;
    }
    case LOCAL_REFLECT:
      x = s->centroid[j] + (s->centroid[j]-v[d].x[j]);
      break;
    case LOCAL_EXPAND:
      x = s->reflected[j] + (s->reflected[j]-s->centroid[j]);
      break;
    case LOCAL_OUTSIDE:
      x = s->centroid[j] + 0.5*(s->reflected[j]-s->centroid[j]);
      break;
    case LOCAL_INSIDE:
      x = s->centroid[j] + 0.5*(v[d].x[j]-s->centroid[j]);
      break;
    case LOCAL_SHRINK:
      x = v[0].x[j] + 0.5*(v[s->index].x[j]-v[0].x[j]);
      break;
    default:
      return 0;
    }
    if (!isfinite(x)) return 0;
    s->probe[j] = x < s->lo[j] ? s->lo[j] : x > s->hi[j] ? s->hi[j] : x;
  }
  return 1;
}

/* Insert a vertex into an already ranked prefix. Ties keep their order. */
static void insert_vertex(ga_local_context *s, size_t i)
{
  local_vertex *v = s->vertices, item = v[i];
  while (i && local_better(s, item.value, v[i-1].value)) {
    v[i] = v[i-1];
    --i;
  }
  v[i] = item;
}

static void simplex_update(ga_local_context *s, double value)
{
  size_t i, j, d = s->dim;
  local_vertex *v = s->vertices;
  const double *point = s->probe;
  if (s->phase == LOCAL_VERTICES || s->phase == LOCAL_SHRINK) {
    memcpy(v[s->index].x, point, d*sizeof(double));
    v[s->index].value = value;
    if (++s->index <= d) return;
    for (i = 1; i <= d; ++i) insert_vertex(s, i);
  } else {
    if (s->phase == LOCAL_REFLECT) {
      if (local_better(s, value, v[0].value)) s->phase = LOCAL_EXPAND;
      else if (!local_better(s, value, v[d-1].value))
        s->phase = local_better(s, value, v[d].value) ? LOCAL_OUTSIDE : LOCAL_INSIDE;
      if (s->phase != LOCAL_REFLECT) {
        memcpy(s->reflected, point, d*sizeof(double));
        s->reflection = value;
        return;
      }
    } else if (s->phase == LOCAL_EXPAND) {
      if (!local_better(s, value, s->reflection)) {
        point = s->reflected;
        value = s->reflection;
      }
    } else if (s->phase == LOCAL_OUTSIDE ? local_better(s, s->reflection, value)
                                         : !local_better(s, value, v[d].value)) {
      s->phase = LOCAL_SHRINK;
      s->index = 1;
      return;
    }
    memcpy(v[d].x, point, d*sizeof(double));
    v[d].value = value;
    insert_vertex(s, d);
  }
  /* Incremental mean avoids summing d large coordinates. */
  for (j = 0; j < d; ++j) {
    double mean = v[0].x[j];
    for (i = 1; i < d; ++i) mean += (v[i].x[j]-mean)/(i+1);
    s->centroid[j] = mean;
  }
  s->phase = LOCAL_REFLECT;
}

static void hill_update(ga_local_context *s, int improved)
{
  size_t i = s->index;
  double delta = s->delta[i];
  if (improved) {
    s->failed[i] = 0;
    s->delta[i] = copysign(fmin(fmax(1.0, s->step), fabs(delta)*1.2), delta);
  } else {
    delta = -delta;
    s->failed[i] ^= 1;
    if (!s->failed[i])
      delta = copysign(fmax(fmin(1e-10, s->step), fabs(delta)*0.5), delta);
    s->delta[i] = delta;
  }
  s->index = (i+1)%s->dim;
}

GAULFUNC ga_pso_status ga_local_run(ga_local_context *s, uint64_t evaluations)
{
  ga_pso_result *r;
  if (!s) return GA_PSO_INVALID;
  if (s->terminal) return s->terminal;
  r = s->result;
  /* Hybrid entry borrows an already scored global record. */
  if (s->phase == LOCAL_START && r->best_evaluation) begin_search(s);
  while (evaluations) {
    int improved;
    double value;
    if (r->evaluations == UINT64_MAX) return s->terminal = GA_PSO_OVERFLOW;
    if (!propose(s)) return s->terminal = GA_PSO_NUMERIC_ERROR;
    value = s->objective(s->probe, s->dim, s->userdata);
    ++r->evaluations;
    --evaluations;
    if (!isfinite(value)) return s->terminal = GA_PSO_BAD_SCORE;
    improved = !r->best_evaluation || local_better(s, value, r->best_value);
    if (improved) {
      memcpy(s->best, s->probe, s->dim*sizeof(double));
      r->best_value = value;
      r->best_evaluation = r->evaluations;
    }
    if (s->phase == LOCAL_START) begin_search(s);
    else if (s->phase == LOCAL_AXIS) hill_update(s, improved);
    else simplex_update(s, value);
    if (s->opt.use_target && !local_better(s, s->opt.target, r->best_value)) {
      r->first_hit = r->evaluations;
      return s->terminal = GA_PSO_TARGET;
    }
    if (s->opt.progress && !s->opt.progress(r, s->userdata)) return GA_PSO_CANCELLED;
  }
  return GA_PSO_OK;
}

GAULFUNC ga_pso_status ga_local_get_result(const ga_local_context *s,
                                           ga_pso_result *result,
                                           double *position, size_t capacity)
{
  if (!s || !result || !position || capacity < s->dim) return GA_PSO_INVALID;
  if (!s->result->best_evaluation) return GA_PSO_EMPTY;
  *result = *s->result;
  memcpy(position, s->best, s->dim*sizeof(double));
  return GA_PSO_OK;
}
