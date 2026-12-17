/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Ant System for symmetric tours. See docs/aco-api.md. */
#include "gaul.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
  size_t n;
  const int *weights;
  double *trail, *cumulative;
  int *choices;
  unsigned char *seen;
  ga_mt19937 *rng;
} colony;

GAULFUNC void ga_aco_tsp_defaults(ga_aco_tsp_options *options)
{
  if (!options) return;
  options->evaporation = 0.25;
  options->seed = 0;
  options->ants = 8;
  options->attempts = 2048;
  options->two_opt_tours = 0;
  options->two_opt_probes = 0;
}

/* All bounds are nonzero and both streams are private to the call. */
static size_t draw_city(ga_mt19937 *rng, size_t bound)
{
  uint32_t v;
  ga_mt19937_bounded(rng, (uint32_t)bound, &v);
  return v;
}

static int choose_city(colony *c, int from)
{
  size_t v, count = 0, row = (size_t)from * c->n;
  double total = 0, x;
  for (v = 0; v < c->n; ++v) {
    double d;
    if (c->seen[v] || c->weights[row+v] < 0) continue;
    d = 1.0 + c->weights[row+v];
    total += c->trail[row+v] / (d * d);
    c->choices[count] = (int)v;
    c->cumulative[count++] = total;
  }
  if (!count) return -1;
  ga_mt19937_uniform(c->rng, &x);
  x *= total;
  for (v = 0; v + 1 < count; ++v)
    if (x < c->cumulative[v]) break;
  return c->choices[v];
}

/* UINT64_MAX is outside the range of a cycle of n nonnegative int edges. */
static uint64_t construct_tour(colony *c, int *path)
{
  size_t i;
  uint64_t cost = 0;
  int closing;
  memset(c->seen, 0, c->n);
  path[0] = (int)draw_city(c->rng, c->n);
  for (i = 1; i < c->n; ++i) {
    int u = path[i-1];
    c->seen[u] = 1;
    path[i] = choose_city(c, u);
    if (path[i] < 0) return UINT64_MAX;
    cost += c->weights[u*c->n + path[i]];
  }
  closing = c->weights[path[c->n-1]*c->n + path[0]];
  if (closing < 0) return UINT64_MAX;
  return cost + closing;
}

static uint64_t improve_tour(const colony *c, ga_mt19937 *local, int *path,
                             uint64_t cost, uint32_t probes, ga_aco_tsp_result *stats)
{
  size_t n = c->n;
  const int *w = c->weights;
  stats->probes += probes;
  while (probes--) {
    size_t i = draw_city(local, n);
    size_t j = (i + 2 + draw_city(local, n-3)) % n;
    size_t a, b, u, v;
    int64_t gain;
    if (i > j) {
      size_t tmp = i;
      i = j;
      j = tmp;
    }
    a = path[i];
    b = path[i+1];
    u = path[j];
    v = path[(j+1) % n];
    if (w[a*n+u] < 0 || w[b*n+v] < 0) continue;
    gain = (int64_t)w[a*n+b] + w[u*n+v] - w[a*n+u] - w[b*n+v];
    if (gain <= 0) continue;
    cost -= (uint64_t)gain;
    ++stats->moves;
    for (++i; i < j; ++i, --j) {
      int tmp = path[i];
      path[i] = path[j];
      path[j] = tmp;
    }
  }
  return cost;
}

static void update_trails(colony *c, double evaporation, const int *paths,
                          const uint64_t *costs, size_t count)
{
  size_t i, k, n = c->n;
  for (i = 0; i < n*n; ++i) {
    c->trail[i] *= 1.0 - evaporation;
    if (c->trail[i] < 1e-6) c->trail[i] = 1e-6;
  }
  for (k = 0; k < count; ++k) {
    const int *path = paths + k*n;
    if (costs[k] == UINT64_MAX) continue;
    for (i = 0; i < n; ++i) {
      size_t u = path[i], v = path[(i+1) % n];
      c->trail[u*n+v] += 10.0 / (1.0 + (double)costs[k]);
      c->trail[v*n+u] = c->trail[u*n+v];
    }
  }
}

GAULFUNC ga_aco_status ga_aco_tsp(int n, const int *weights, size_t weight_count,
                                 const ga_aco_tsp_options *options,
                                 int *tour, size_t tour_capacity,
                                 ga_aco_tsp_result *result)
{
  ga_aco_tsp_options defaults;
  ga_aco_tsp_result stats = {0};
  ga_aco_status status = GA_ACO_NO_MEMORY;
  colony c = {0};
  ga_mt19937 *local = NULL;
  int *paths;
  uint64_t *costs;
  size_t i, j, size, batch;
  if (!options) {
    ga_aco_tsp_defaults(&defaults);
    options = &defaults;
  }
  if (n < 3 || !weights || !tour || !result || !options->ants || !options->attempts ||
      !(options->evaporation >= 0 && options->evaporation <= 1) ||
      (!options->two_opt_tours != !options->two_opt_probes) ||
      (n < 4 && options->two_opt_tours))
    return GA_ACO_INVALID;
  size = (size_t)n;
  batch = options->ants < options->attempts ? options->ants : options->attempts;
  if (size > SIZE_MAX / sizeof(double) / size || weight_count != size*size ||
      tour_capacity < size || batch > SIZE_MAX / sizeof(*paths) / size ||
      batch > SIZE_MAX / sizeof(*costs))
    return GA_ACO_INVALID;
  for (i = 0; i < size; ++i) {
    if (weights[i*size+i]) return GA_ACO_INVALID;
    for (j = 0; j < i; ++j)
      if (weights[i*size+j] < -1 || weights[i*size+j] != weights[j*size+i])
        return GA_ACO_INVALID;
  }

  c.n = size;
  c.weights = weights;
  c.trail = malloc(size*size * sizeof(*c.trail));
  c.cumulative = malloc(size * sizeof(*c.cumulative));
  c.choices = malloc(size * sizeof(*c.choices));
  c.seen = malloc(size);
  paths = malloc(batch*size * sizeof(*paths));
  costs = malloc(batch * sizeof(*costs));
  c.rng = ga_mt19937_create(options->seed);
  if (options->two_opt_tours)
    local = ga_mt19937_create(options->seed ^ 0x80000000u);
  if (!c.trail || !c.cumulative || !c.choices || !c.seen || !paths || !costs ||
      !c.rng || (options->two_opt_tours && !local)) goto cleanup;

  for (i = 0; i < size*size; ++i) c.trail[i] = 1.0;
  while (stats.attempts < options->attempts) {
    size_t count = options->attempts - stats.attempts;
    if (count > batch) count = batch;
    for (i = 0; i < count; ++i) {
      int *path = paths + i*size;
      costs[i] = construct_tour(&c, path);
      ++stats.attempts;
      if (costs[i] == UINT64_MAX) continue;
      if (stats.feasible < options->two_opt_tours)
        costs[i] = improve_tour(&c, local, path, costs[i], options->two_opt_probes, &stats);
      if (!stats.feasible || costs[i] < stats.cost) {
        stats.cost = costs[i];
        stats.best_attempt = stats.attempts;
        memcpy(tour, path, size * sizeof(*tour));
      }
      ++stats.feasible;
    }
    update_trails(&c, options->evaporation, paths, costs, count);
  }
  *result = stats;
  status = stats.feasible ? GA_ACO_OK : GA_ACO_NO_TOUR;

cleanup:
  ga_mt19937_destroy(local);
  ga_mt19937_destroy(c.rng);
  free(costs);
  free(paths);
  free(c.seen);
  free(c.choices);
  free(c.cumulative);
  free(c.trail);
  return status;
}
