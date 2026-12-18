/* SPDX-License-Identifier: GPL-2.0-or-later */
/* One isolated process per trial. Large buffers stay off the Windows stack. */
#include "adaptive.h"
#include <stdint.h>

enum { AXES, EIGEN, HESSIAN, AUTO_FRAME, KNOWN, LIMIT = 100000 };
enum { CAPACITY = 200, CHECKS = 4 };
static const int budgets[CHECKS] = {LIMIT, 250000, 500000, 1000000};
typedef struct {
  int calls, probes, fits, hit, uses[3];
  double best, returned, observed, elapsed;
} result;
typedef struct {
  real_task task;
  rotation rot;
  double sigma, step;
  int count, scaling, stencil;
  uint32_t noise;
  result r;
} objective;

static double noise_draw(objective *obj)
{
  uint32_t x = obj->noise;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  obj->noise = x;
  return (x + .5)/4294967296.0;
}

/* Only the observed value is available for ranking and adaptation. */
static double score(const double *x, void *data)
{
  objective *obj = data;
  result *r = &obj->r;
  double value = rotated_value(&obj->rot, &obj->task, x), observed = value;
  if (obj->sigma) {
    double radius = sqrt(-2*log(noise_draw(obj)));
    observed += obj->sigma * radius * cos(6.283185307179586*noise_draw(obj));
  }
  if (!isfinite(observed)) exit(EXIT_FAILURE);
  ++r->calls;
  if (value < r->best) r->best = value;
  if (!r->hit && value <= 1e-6) r->hit = r->calls;
  if (observed < r->observed) {
    r->observed = observed;
    r->returned = value;
  }
  return observed;
}

static void fit(objective *obj, frame *axes, const double *point)
{
  frame matrix = {0};
  const real_task *t = &obj->task;
  double anchor[D], h = obj->step * (t->hi-t->lo);
  int j, before = obj->r.calls;
  for (j = 0; j < t->n; ++j) {
    double x = point[j];
    if (x < t->lo + 2*h) x = t->lo + 2*h;
    if (x > t->hi - 2*h) x = t->hi - 2*h;
    anchor[j] = x;
  }
  curvature(&matrix, anchor, t->n, h, obj->stencil, score, obj);
  if (!estimate_frame(axes, &matrix, t->n)) exit(EXIT_FAILURE);
  obj->r.probes += obj->r.calls-before;
  ++obj->r.fits;
}

static void trial(objective *obj, const profile *cfg, int policy, int interval,
                  unsigned seed, double deadline)
{
  static member pop[CAPACITY], next[CAPACITY], archive[2*CAPACITY], initial[CAPACITY];
  static frame covariance, hessian;
  result *r = &obj->r, last = {0};
  const real_task *t = &obj->task;
  int i, j, g, n = t->n, size = 0, slot = 0, order[CAPACITY], perm[CAPACITY];
  int count = obj->count, checkpoint = 0;
  int limit = obj->scaling ? budgets[CHECKS-1] : LIMIT;
  result snapshots[CHECKS];
  pair memory[H];
  double rate[3] = {0}, start = monotonic_seconds();
  r->best = r->observed = HUGE_VAL;
  obj->noise = seed ^ 0x9e3779b9u;
  if (!obj->noise) obj->noise = 1;
  random_seed(seed);
  if (policy == KNOWN) memcpy(hessian.row, obj->rot.q, sizeof(hessian.row));
  for (i = 0; i < H; ++i) memory[i].f = memory[i].cr = .5;
  for (i = 0; i < count; ++i) {
    perm[i] = i;
    for (j = 0; j < n; ++j) {
      double u = random_rand()/4294967296.0;
      pop[i].x[j] = t->lo == -t->hi ? t->hi*(2*u-1) : t->lo+(t->hi-t->lo)*u;
    }
    pop[i].value = score(pop[i].x, obj);
  }
  memcpy(initial, pop, count*sizeof(*pop));
  for (g = 1; ; ++g) {
    int available = size, tries[3] = {0}, wins[3] = {0};
    double weight[3], total = 0;
    successes s = {0};
    if (deadline) {
      r->elapsed = monotonic_seconds() - start;
      if (r->elapsed > deadline) break;
      last = *r;
    } else if (r->calls == limit) break;
    for (i = 0; i < count; ++i) {
      for (j = i; j && pop[order[j-1]].value > pop[i].value; --j)
        order[j] = order[j-1];
      order[j] = i;
    }
    if ((policy == HESSIAN || policy == AUTO_FRAME) &&
        (g == 1 || (interval && (g-1)%interval == 0)) &&
        (deadline || limit-r->calls > 2*n*n+1))
      fit(obj, &hessian, pop[order[0]].x);
    if ((policy == EIGEN || policy == AUTO_FRAME) && (g-1)%10 == 0) {
      const double *points[CAPACITY];
      for (i = 0; i < count; ++i) points[i] = pop[i].x;
      if (!covariance_frame(&covariance, points, count, n)) exit(EXIT_FAILURE);
    }
    if (policy == AUTO_FRAME)
      for (j = 0; j < 3; ++j) {
        weight[j] = exp(8*rate[j]);
        total += weight[j];
      }
    for (i = 0; i < count; ++i) {
      member child = pop[i];
      int arm = policy == KNOWN ? HESSIAN : policy;
      if (policy == AUTO_FRAME) {
        double u = uniform_open()*total;
        arm = u < weight[0] ? AXES : u < weight[0]+weight[1] ? EIGEN : HESSIAN;
      }
      ++tries[arm];
      ++r->uses[arm];
      child.params = sample(cfg->mode, child.params, memory);
      mutate(&child, pop, count, i, n, cfg->donor, perm, order, archive, available,
             arm == AXES ? NULL : arm == EIGEN ? &covariance : &hessian);
      if (real_clip(t, child.x) < 0) exit(EXIT_FAILURE);
      child.value = score(child.x, obj);
      if (obj->scaling && r->calls == budgets[checkpoint]) snapshots[checkpoint++] = *r;
      if (!deadline && r->calls == limit) break;
      next[i] = child.value <= pop[i].value ? child : pop[i];
      if (child.value < pop[i].value) {
        ++wins[arm];
        record(&s, child.params, cfg->mode == SHADE ? pop[i].value-child.value : 1);
        archive[size++] = pop[i];
      }
    }
    if (!deadline && r->calls == limit) break;
    while (size > count) {
      int drop = random_int(size);
      --size;
      archive[drop] = archive[size];
    }
    update(cfg->mode, memory, &slot, s);
    for (j = 0; j < 3; ++j)
      if (tries[j]) rate[j] = .8*rate[j] + .2*wins[j]/tries[j];
    memcpy(pop, next, count*sizeof(*pop));
  }
  if (deadline) {
    if (!last.calls) exit(EXIT_FAILURE);
    *r = last;
  }
  for (i = 0; i < count; ++i) {
    for (j = 0; j < n; ++j) printf(j ? ",%.17g" : "%.17g", initial[i].x[j]);
    putchar(i == count-1 ? '\n' : ' ');
  }
  if (obj->scaling) {
    if (checkpoint != CHECKS) exit(EXIT_FAILURE);
    for (i = 0; i < CHECKS; ++i) {
      const result *s = &snapshots[i];
      printf("%d %d %d %d %.17g %.17g\n", s->calls, s->probes, s->uses[2],
             s->hit, s->returned, alignment(&hessian, &obj->rot, n));
    }
    return;
  }
  printf("%d %d %d %d %d %d %d %.17g %.17g %.17g %.17g\n",
         r->calls, r->probes, r->fits, r->hit, r->uses[0], r->uses[1], r->uses[2],
         r->best, r->returned, r->elapsed,
         !deadline && r->fits ? alignment(&hessian, &obj->rot, n) : -1.0);
}

static double number(const char *arg, double max)
{
  char *end;
  double value = strtod(arg, &end);
  if (end == arg || *end || !(value >= 0 && value <= max)) exit(EXIT_FAILURE);
  return value;
}

int main(int argc, char **argv)
{
  static objective obj;
  static const char *names[] = {"axes", "eigen", "hessian", "auto", "known"};
  size_t i;
  int policy, ellipsoid;
  obj.scaling = argc == 8;
  if (!obj.scaling && argc != 10) return EXIT_FAILURE;
  ellipsoid = !strcmp(argv[1], "ellipsoid");
  if (!real_init(&obj.task, ellipsoid ? "sphere" : argv[1], (int)number(argv[2], D)) ||
      !read_rotation(&obj.rot, &obj.task, ellipsoid)) return EXIT_FAILURE;
  for (policy = 0; policy <= KNOWN; ++policy)
    if (!strcmp(argv[5], names[policy])) break;
  if (obj.scaling && !strcmp(argv[5], "directional")) {
    obj.stencil = DIRECTION_DIFF;
    policy = HESSIAN;
  } else if (obj.scaling && !strcmp(argv[5], "forward")) {
    obj.stencil = FORWARD_MIXED;
    policy = HESSIAN;
  }
  if (policy > KNOWN || (strcmp(argv[4], "jade") && strcmp(argv[4], "shade"))) return EXIT_FAILURE;
  obj.step = number(argv[6], .1);
  obj.count = N;
  if (obj.scaling) {
    double count = number(argv[7], CAPACITY);
    if ((policy != HESSIAN && policy != KNOWN) ||
        (count != 50 && count != 100 && count != 200)) return EXIT_FAILURE;
    obj.count = (int)count;
  } else obj.sigma = number(argv[7], 1);
  if (!obj.step) return EXIT_FAILURE;
  for (i = 0; i < sizeof(profiles)/sizeof(*profiles); ++i)
    if (!strcmp(profiles[i].name, argv[4])) {
      trial(&obj, &profiles[i], policy, obj.scaling ? 0 : (int)number(argv[8], LIMIT),
            (unsigned)number(argv[3], 4294967295.0), obj.scaling ? 0 : number(argv[9], 1000)/1000);
      return fflush(stdout) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
  return EXIT_FAILURE;
}
