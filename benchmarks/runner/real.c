/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "real.h"
#include "../continuous/tasks.h"
#include "../multi/zdt.h"
#include "../multi/survival.h"
#include "../continuous/rotation.h"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { COUNT = 100, DIM = ZDT_DIM, LIVE_LIMIT = 10000 };
/* Private same-host trace: offspring and survivor pairs, cumulative
 * times and, for scaling trials, first front size and mutant count. */
typedef struct {
  real_task task;
  unsigned budget, calls, hit[3];
  unsigned long long repairs;
  int early, peak, partial;
  const char *failure;
  double best, champion[DIM], positions[COUNT][DIM];
  int zdt, last_size;
  double (*last)[DIM];
  ga_elitism_type survival;
  policy mode;
  int pairs, mutants;
  unsigned long long crossed, mutated;
  candidate parents[POOL_LIMIT/2];
  int timing, target, stride, scale, phase, first_front;
  unsigned extra_cost;
  volatile double work;
  double start, selection, elapsed;
  double *frames;
} run;

static int done(const run *r)
{
  return r->failure || r->calls >= r->budget || (r->early && r->hit[2]);
}

static void vector(const run *r, const double *x)
{
  int i;
  for (i = 0; i < r->task.n; ++i) printf(i ? ",%.17g" : "%.17g", x[i]);
}

static void event(const run *r, const char *label, int g)
{
  printf("event %s %u %d %.17g ", label, r->calls, g, r->best);
  vector(r, r->champion);
  putchar('\n');
}

static void snapshot(const run *r, const char *label, population *pop)
{
  int i, size = pop ? pop->size : r->calls < COUNT ? (int)r->calls : COUNT;
  printf("population %s %u", label, r->calls);
  for (i = 0; i < size; ++i) {
    putchar(' ');
    vector(r, pop ? (double *)pop->entity_iarray[i]->chromosome[0] : r->positions[i]);
  }
  putchar('\n');
}

/* Store the initial points in call order before GAUL can rank them.
 * For PSO the same buffer tracks the latest position of each particle. */
static double measure(run *r, const double *x, int live, int swarm)
{
  static const double target[] = {1e-2, 1e-4, 1e-6};
  double value;
  int i;
  if (done(r)) {
    r->partial = 1;
    return NAN;
  }
  if (live > r->peak) r->peak = live;
  if (live > 10000 || (r->calls % (r->timing ? 10000 : COUNT) == 0 && peak_bytes() > 1073741824.0)) {
    r->failure = "resource";
    return NAN;
  }
  if (swarm || r->calls < COUNT)
    memcpy(r->positions[r->calls % COUNT], x, r->task.n * sizeof(double));
  ++r->calls;
  if (r->zdt) {
    double second = zdt_second(r->zdt, x);
    if (r->extra_cost) {
      unsigned j;
      double work = x[0];
      for (j = 0; j < r->extra_cost; ++j) work = sin(work+0.25);
      r->work = work;
    }
    if (!isfinite(second)) {
      r->failure = "nonfinite";
      return NAN;
    }
    if (r->timing) {
      double *p = r->frames + (r->calls-1)/r->target*r->stride + 2*((r->calls-1)%r->target);
      p[0] = x[0];
      p[1] = second;
      return second;
    }
    printf("point %.17g %.17g\n", x[0], second);
    if (r->calls == COUNT) snapshot(r, "initial", NULL);
    return second;
  }
  value = real_value(&r->task, x, r->task.n);
  if (!isfinite(value)) {
    r->failure = "nonfinite";
    return NAN;
  }
  for (i = 0; i < 3; ++i)
    if (!r->hit[i] && fabs(value) <= target[i]) r->hit[i] = r->calls;
  if (r->calls == 1 || value < r->best) {
    r->best = value;
    memcpy(r->champion, x, r->task.n * sizeof(double));
    event(r, "improvement", 0);
  }
  if (r->calls == 1 || r->calls == 100 || r->calls == 1000 ||
      r->calls == 10000 || r->calls == r->budget)
    event(r, "checkpoint", 0);
  if (r->calls == COUNT) snapshot(r, "initial", NULL);
  return value;
}

static double uniform(void)
{
  return random_rand() / 4294967296.0;
}

static boolean seed_real(population *pop, entity *item)
{
  run *r = ga_population_get_data(pop);
  double lo = r->task.lo, hi = r->task.hi;
  double *x = item->chromosome[0];
  int i;
  for (i = 0; i < r->task.n; ++i) {
    double u = uniform();
    x[i] = lo == -hi ? hi*(2*u-1) : lo+(hi-lo)*u;
  }
  return TRUE;
}

static void blend(population *pop, entity *a, entity *b, entity *c, entity *d)
{
  int i;
  double *x = a->chromosome[0], *y = b->chromosome[0];
  double *p = c->chromosome[0], *q = d->chromosome[0];
  run *r = ga_population_get_data(pop);
  r->crossed += 2;
  for (i = 0; i < pop->len_chromosomes; ++i) {
    double u = 2*uniform()-0.5;
    p[i] = x[i] + u*(y[i]-x[i]);
    q[i] = y[i] + u*(x[i]-y[i]);
  }
}

static void drift(population *pop, entity *parent, entity *child)
{
  run *r = ga_population_get_data(pop);
  double *x = child->chromosome[0];
  int i = random_int(r->task.n);
  ++r->mutated;
  memcpy(x, parent->chromosome[0], r->task.n*sizeof(double));
  x[i] += 0.1*(r->task.hi-r->task.lo)*random_unit_gaussian();
}

static boolean score_real(population *pop, entity *item)
{
  run *r = ga_population_get_data(pop);
  double *x = item->chromosome[0];
  int repairs;
  if (done(r)) {
    r->partial = 1;
    return FALSE;
  }
  repairs = real_clip(&r->task, x);
  if (repairs > 0) r->repairs += repairs;
  if (r->zdt) {
    item->fitvector[0] = -x[0];
    item->fitvector[1] = -measure(r, x, pop->size, 0);
    item->fitness = item->fitvector[0] + item->fitvector[1];
    return isfinite(item->fitness);
  }
  item->fitness = -measure(r, x, pop->size, 0);
  return isfinite(item->fitness);
}

static int truncate_pool(run *r, population *pop, int generation)
{
  candidate pool[POOL_LIMIT];
  int i, n = 0, expected = r->target + 2*r->pairs + r->mutants;
  if (r->scale) {
    int total = generation*r->target;
    int correction = r->target == 250 && generation%2 ? r->phase : 0;
    if (r->mutated != (unsigned)(total/10+correction) ||
        r->crossed+r->mutated != (unsigned)total) return 0;
  } else if (r->crossed != (unsigned long long)generation * 2 * r->pairs ||
             r->mutated != (unsigned long long)generation * r->mutants) return 0;
  if (pop->size != (generation ? expected : r->target)) return 0;
  for (i = 0; i < pop->size; ++i) {
    entity *e = pop->entity_iarray[i];
    pool[i].x = -e->fitvector[0];
    pool[i].y = -e->fitvector[1];
  }
  if (r->timing) {
    double begin = monotonic_seconds();
    int ok = r->timing == 2 ? interval_select(pool, pop->size, r->target, r->mode)
                            : bounded_select(pool, pop->size, r->target, r->mode);
    r->selection += monotonic_seconds() - begin;
    if (!ok) return 0;
  } else if (!bounded_select(pool, pop->size, COUNT, r->mode)) return 0;
  /* Deleting from the tail preserves the order of the retained parents. */
  r->first_front = 0;
  for (i = 0; i < pop->size; ++i) {
    if (!pool[i].rank) ++r->first_front;
    if (pool[i].keep) r->parents[n++] = pool[i];
  }
  for (i = pop->size - 1; i >= 0; --i)
    if (!pool[i].keep) ga_entity_dereference_by_rank(pop, i);
  /* After initialization let GAUL rank the whole union before this hook. */
  return n == r->target && ga_population_set_stablesize(pop, expected);
}

static boolean generation_real(int g, population *pop)
{
  run *r = ga_population_get_data(pop);
  if (r->partial || r->failure) return FALSE;
  if (r->mode && !truncate_pool(r, pop, g)) {
    r->failure = "invalid_pool";
    return FALSE;
  }
  if (r->timing) {
    double *frame = r->frames + g*r->stride;
    int i;
    for (i = 0; i < r->target; ++i) {
      frame[2*r->target+2*i] = r->parents[i].x;
      frame[2*r->target+2*i+1] = r->parents[i].y;
    }
    frame[4*r->target] = r->elapsed = monotonic_seconds() - r->start;
    frame[4*r->target+1] = r->selection;
    if (r->scale) {
      frame[4*r->target+2] = r->first_front;
      frame[4*r->target+3] = (double)r->mutated;
      /* Pair crossover produces two children. Balance 24 and 26 mutants
       * over consecutive batches, reversing the starting phase by seed. */
      if (r->target == 250) {
        r->mutants = 25 + (g%2 ? -r->phase : r->phase);
        r->pairs = (250-r->mutants)/2;
        pop->mutation_ratio = r->mutants/250.0;
        pop->crossover_ratio = r->pairs/250.0;
      }
      return !done(r);
    }
    return !done(r) && (r->elapsed <= 0.150 || r->calls < 100000);
  }
  if (r->zdt) {
    int i;
    /* Preserve the last completed population if the next batch is cut short. */
    r->last_size = pop->size;
    printf("survivors %d %u %.0f", g, r->calls, peak_bytes());
    for (i = 0; i < pop->size; ++i) {
      entity *e = pop->entity_iarray[i];
      memcpy(r->last[i], e->chromosome[0], sizeof r->last[i]);
      printf(" %.17g %.17g", -e->fitvector[0], -e->fitvector[1]);
    }
    putchar('\n');
  } else event(r, "generation", g);
  return !done(r);
}

/* GAUL creates all offspring before evaluation. Limit allocation at selection. */
static boolean limit(population *pop, int children)
{
  run *r = ga_population_get_data(pop);
  if (pop->size + children > LIVE_LIMIT) r->failure = "resource";
  if (pop->size > r->peak) r->peak = pop->size;
  return r->failure != NULL;
}

static int tournament(population *pop, int exclude)
{
  run *r = ga_population_get_data(pop);
  int a, b;
  do a = random_int(pop->orig_size); while (a == exclude);
  b = random_int(pop->orig_size);
  return b != exclude && crowded_better(r->parents+b, r->parents+a) ? b : a;
}

static boolean one(population *pop, entity **a)
{
  run *r = ga_population_get_data(pop);
  if (r->mode == NSGA2 || r->mode == HYBRID || r->mode == HYBRID_RANK) {
    *a = pop->entity_iarray[tournament(pop, -1)];
    return ++pop->select_state > r->mutants || limit(pop, 1);
  }
  return ga_select_one_bestof2(pop, a) || limit(pop, 1);
}

static boolean two(population *pop, entity **a, entity **b)
{
  run *r = ga_population_get_data(pop);
  if (r->mode == NSGA2 || r->mode == HYBRID || r->mode == HYBRID_RANK) {
    int first = tournament(pop, -1);
    *a = pop->entity_iarray[first];
    *b = pop->entity_iarray[tournament(pop, first)];
    return ++pop->select_state > r->pairs || limit(pop, 2);
  }
  return ga_select_two_bestof2(pop, a, b) || limit(pop, 2);
}

static void evolve(run *r, int de, unsigned seed, double weight, double cr)
{
  population *pop;
  random_seed(seed);
  if (r->timing) r->start = monotonic_seconds();
  else builtin_snapshot(0);
  if (r->budget) {
    pop = ga_genesis_double(r->target, 1, r->task.n, generation_real, NULL, NULL, NULL,
        score_real, seed_real, NULL, ga_select_one_bestof2, ga_select_two_bestof2,
        drift, blend, NULL, r);
    if (!pop) exit(EXIT_FAILURE);
    if (r->zdt) {
      if (!r->timing) {
        r->last = malloc(LIVE_LIMIT * sizeof *r->last);
        if (!r->last) exit(EXIT_FAILURE);
      }
      ga_population_set_fitness_dimensions(pop, 2);
      pop->select_one = one;
      pop->select_two = two;
    }
    ga_population_set_parameters(pop, GA_SCHEME_DARWIN,
        r->zdt ? r->survival : GA_ELITISM_PARENTS_DIE,
        r->mode ? r->pairs/(double)r->target : 0.9, r->mode ? r->mutants/(double)r->target : 0.1, 0);
    if (de) {
      ga_population_set_differentialevolution_parameters(pop, GA_DE_STRATEGY_RAND,
          GA_DE_CROSSOVER_BINOMIAL, 1, weight, weight, cr);
      ga_differentialevolution(pop, INT_MAX);
    } else ga_evolution(pop, INT_MAX);
    if (r->timing) {
      if (r->scale ? r->calls != r->budget : (r->elapsed <= 0.150 || r->calls < 100000))
        r->failure = "timing_limit";
      ga_extinction(pop);
      return;
    }
    if (!done(r)) r->failure = "extinction";
    if (r->zdt) {
      int i;
      printf("population final %u", r->calls);
      for (i = 0; i < r->last_size; ++i) {
        putchar(' ');
        vector(r, r->last[i]);
      }
      putchar('\n');
      free(r->last);
    } else snapshot(r, r->partial || r->failure ? "partial" : "final",
             r->calls < COUNT ? NULL : pop);
    ga_extinction(pop);
  }
  builtin_snapshot(r->calls);
}

static double particle(const double *x, size_t n, void *data)
{
  run *r = data;
  double value;
  if (n != (size_t)r->task.n) return NAN;
  value = measure(r, x, COUNT, 1);
  if (!r->failure && r->calls % COUNT == 0)
    event(r, "generation", (int)(r->calls / COUNT - 1));
  return value;
}

static void swarm(run *r, unsigned seed)
{
  double lo[DIM], hi[DIM], best[DIM];
  ga_pso_options opt;
  ga_pso_context *ctx = NULL;
  ga_pso_result result;
  ga_pso_status status;
  int i;
  if (!r->budget) return;
  for (i = 0; i < r->task.n; ++i) {
    lo[i] = r->task.lo;
    hi[i] = r->task.hi;
  }
  ga_pso_defaults(&opt, GA_PSO_CLASSIC);
  opt.particles = COUNT;
  opt.seed = seed;
  opt.use_target = r->early;
  opt.target = 1e-6;
  if (ga_pso_create(&ctx, r->task.n, lo, hi, particle, r, &opt) != GA_PSO_OK) {
    r->failure = "pso_create";
    return;
  }
  status = ga_pso_run(ctx, r->budget);
  if (!r->failure && ((status != GA_PSO_OK && status != GA_PSO_TARGET) ||
      ga_pso_get_result(ctx, &result, best, DIM) != GA_PSO_OK ||
      result.evaluations != r->calls || result.best_value != r->best ||
      memcmp(best, r->champion, r->task.n*sizeof(double)))) r->failure = "pso_result";
  snapshot(r, r->calls % COUNT ? "partial" : "final", NULL);
  ga_pso_destroy(ctx);
}

int real_trial(const char *name, const char *algorithm, int n, unsigned budget,
               unsigned seed, int early, double weight, double cr, int timing,
               unsigned population_size, unsigned extra_cost)
{
  run r = {0};
  if (n == ZDT_DIM && (!strcmp(name, "zdt1") || !strcmp(name, "zdt2") || !strcmp(name, "zdt3"))) {
    if (early) return EXIT_FAILURE;
    if (!strcmp(algorithm, "best_set")) r.survival = GA_ELITISM_BEST_SET_SURVIVE;
    else if (!strcmp(algorithm, "pareto_set")) r.survival = GA_ELITISM_PARETO_SET_SURVIVE;
    else {
      r.survival = GA_ELITISM_PARENTS_SURVIVE;
      static const struct { const char *name; policy mode; int pairs, mutants; } profiles[] = {
        {"maximin", MAXIMIN, 90, 10}, {"fronts", FRONTS, 90, 10},
        {"nsga2_190", NSGA2, 90, 10}, {"nsga2", NSGA2, 45, 10},
        {"nsga2_180", NSGA2, 81, 18},
        {"maximin_100", MAXIMIN, 45, 10}, {"maximin_180", MAXIMIN, 81, 18},
        {"hybrid_100", HYBRID, 45, 10}, {"hybrid_180", HYBRID, 81, 18},
        {"hybrid_rank_100", HYBRID_RANK, 45, 10}, {"hybrid_rank_180", HYBRID_RANK, 81, 18}
      };
      size_t i;
      for (i = 0; i < sizeof profiles/sizeof profiles[0]; ++i) {
        if (strcmp(algorithm, profiles[i].name)) continue;
        r.mode = profiles[i].mode;
        r.pairs = profiles[i].pairs;
        r.mutants = profiles[i].mutants;
        break;
      }
      if (!r.mode) return EXIT_FAILURE;
    }
    r.zdt = name[3] - '0';
    r.task.n = n;
    r.task.hi = 1;
  } else if (!real_init(&r.task, name, n)) return EXIT_FAILURE;
  r.budget = budget;
  r.early = early;
  r.target = COUNT;
  if (timing) {
    if (!r.mode || 2*r.pairs+r.mutants != COUNT ||
        (timing == 2 && r.mode == NSGA2)) return EXIT_FAILURE;
    if (population_size) {
      if ((population_size != 100 && population_size != 250 &&
           population_size != 500 && population_size != 1000) ||
          (extra_cost != 0 && extra_cost != 256) || !budget ||
          budget > 100000 || budget%population_size) return EXIT_FAILURE;
      r.scale = 1;
      r.target = (int)population_size;
      r.phase = seed%2 ? 1 : -1;
      r.mutants = r.target/10 + (r.target == 250 ? r.phase : 0);
      r.pairs = (r.target-r.mutants)/2;
      r.extra_cost = extra_cost;
    } else if (budget != 500000) return EXIT_FAILURE;
    r.timing = timing;
    r.stride = 4*r.target + (r.scale ? 4 : 2);
    r.frames = malloc((budget/r.target) * r.stride * sizeof *r.frames);
    if (!r.frames) return EXIT_FAILURE;
  }
  if (!strcmp(algorithm, "pso")) swarm(&r, seed);
  else if (r.zdt || !strcmp(algorithm, "ga") || !strcmp(algorithm, "de"))
    evolve(&r, !strcmp(algorithm, "de"), seed, weight, cr);
  else return EXIT_FAILURE;
  if (peak_bytes() > 1073741824.0) r.failure = "resource";
  if (timing) {
    double rss = peak_bytes();
    size_t frames = r.calls/r.target;
#ifdef _WIN32
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) r.failure = "binary";
#endif
    if (!r.failure && (fwrite(&rss, sizeof rss, 1, stdout) != 1 ||
        fwrite(r.frames, r.stride*sizeof *r.frames, frames, stdout) != frames || fflush(stdout)))
      r.failure = "output";
    free(r.frames);
    return r.failure ? EXIT_FAILURE : EXIT_SUCCESS;
  }
  if (r.mode) printf("operators %llu %llu\n", r.crossed, r.mutated);
  printf("targets %u %u %llu\n", r.hit[0], r.hit[1], r.repairs);
  printf("end %u %u %d %.0f %s\n", r.calls, r.hit[2], r.peak, peak_bytes(),
         r.failure ? r.failure : early && r.hit[2] ? "target" : "budget");
  return fflush(stdout) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
