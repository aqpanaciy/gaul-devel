/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Standalone DE experiment. Keep the public GAUL operators unchanged. */
#include <gaul.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tasks.h"
#include "rotation.h"
#include "basis.h"

enum { N = 100, D = 20, H = 100, GENERATIONS = 999 };
enum control { FIXED, JDE, JADE, SHADE };
enum mutation { RAND_ONE, TOP_FIVE, VARIABLE_TOP };
typedef struct {
  const char *name;
  enum control mode;
  enum mutation donor;
  double f, cr;
} profile;
static const profile profiles[] = {
  {"base", FIXED, RAND_ONE, .8, .9},
  {"grid", FIXED, RAND_ONE, .35, .1},
  {"rosen", FIXED, RAND_ONE, .5, .9},
  {"center", FIXED, RAND_ONE, .5, .5},
  {"jde", JDE, RAND_ONE, .5, .9},
  {"jade-rand", JADE, RAND_ONE, .5, .5},
  {"shade-rand", SHADE, RAND_ONE, .5, .5},
  {"fixed-top", FIXED, TOP_FIVE, .5, .5},
  {"fixed-var", FIXED, VARIABLE_TOP, .5, .5},
  {"jade", JADE, TOP_FIVE, .5, .5},
  {"shade", SHADE, VARIABLE_TOP, .5, .5}
};

typedef struct { double f, cr; } pair;
typedef struct { double x[D], value; pair params; } member;
typedef struct { double weight, f, square, cr; } successes;

static double uniform_open(void)
{
  return (random_rand() + .5) / 4294967296.0;
}

static pair sample(enum control mode, pair parent, const pair *memory)
{
  pair p = parent;
  if (mode == JDE) {
    if (uniform_open() < .1) p.f = .1 + .9 * uniform_open();
    if (uniform_open() < .1) p.cr = uniform_open();
  } else if (mode == JADE || mode == SHADE) {
    const double pi = 3.14159265358979323846;
    pair m = memory[mode == JADE ? 0 : random_int(H)];
    double radius = sqrt(-2 * log(uniform_open()));
    p.cr = m.cr + .1 * radius * cos(2 * pi * uniform_open());
    if (p.cr < 0) p.cr = 0;
    if (p.cr > 1) p.cr = 1;
    do p.f = m.f + .1 * tan(pi * (uniform_open() - .5)); while (p.f <= 0);
    if (p.f > 1) p.f = 1;
  }
  return p;
}

static void record(successes *s, pair p, double weight)
{
  s->weight += weight;
  s->f += weight * p.f;
  s->square += weight * p.f * p.f;
  s->cr += weight * p.cr;
}

static void update(enum control mode, pair *memory, int *slot, successes s)
{
  if (!s.weight) return;
  if (mode == JADE) {
    memory->f = .9 * memory->f + .1 * (s.square / s.f);
    memory->cr = .9 * memory->cr + .1 * (s.cr / s.weight);
  } else if (mode == SHADE) {
    memory[*slot].f = s.square / s.f;
    memory[*slot].cr = s.cr / s.weight;
    *slot = (*slot + 1) % H;
  }
}

/* Preserve the persistent partial shuffle and draw order of ga_de.c. */
static void pick(int *perm, int target)
{
  int j, k, tmp;
  for (j = 0; j < 3; ++j) {
    do k = j + random_int(N-j); while (perm[k] == target);
    tmp = perm[j];
    perm[j] = perm[k];
    perm[k] = tmp;
  }
}

static void mutate(member *child, const member *pop, int i, int n,
                   enum mutation donor, int *perm, const int *order,
                   const member *archive, int size, const frame *axes)
{
  int step, k = random_int(n);
  const double *a, *b, *c;
  pair p = child->params;
  if (donor == RAND_ONE) {
    pick(perm, i);
    a = pop[perm[0]].x;
    b = pop[perm[1]].x;
    c = pop[perm[2]].x;
  } else {
    int r1, r2, top = donor == TOP_FIVE ? 5 : (int)(2.5 + 18 * uniform_open());
    a = pop[order[random_int(top)]].x;
    do r1 = random_int(N); while (r1 == i);
    do r2 = random_int(N + size); while (r2 == i || r2 == r1);
    b = pop[r1].x;
    c = r2 < N ? pop[r2].x : archive[r2-N].x;
  }
  if (axes) {
    double delta[D];
    int mask[D];
    for (step = 0; step < n; ++step) {
      double base = pop[i].x[k] + p.f * (a[k] - pop[i].x[k]);
      delta[k] = (base + p.f * (b[k] - c[k])) - pop[i].x[k];
      mask[k] = !step || random_boolean_prob(p.cr);
      k = (k + 1) % n;
    }
    project_step(child->x, delta, axes, mask, n);
    return;
  }
  for (step = 0; step < n; ++step) {
    if (!step || random_boolean_prob(p.cr)) {
      double base = donor == RAND_ONE ? a[k] :
          pop[i].x[k] + p.f * (a[k] - pop[i].x[k]);
      child->x[k] = base + p.f * (b[k] - c[k]);
    }
    k = (k + 1) % n;
  }
}

typedef struct {
  int calls, hit;
  double best, elapsed;
} checkpoint;

enum basis_mode { ORIGINAL, COVARIANCE, SWITCHING, KNOWN, DIRECTIONAL, HESSIAN, MULTI, STEPS };
enum restart_mode { NEVER, UNIFORM_BOX, LOCAL };
typedef struct { enum basis_mode basis; enum restart_mode restart; int recover; } experiment;

typedef struct {
  const rotation *rot;
  const real_task *task;
  int calls, hit[3];
  double best;
} measurements;

static double evaluate(const double *x, void *context)
{
  static const double targets[] = {1e-2, 1e-4, 1e-6};
  measurements *m = context;
  int j;
  double value = m->rot ? rotated_value(m->rot, m->task, x) :
                          real_value(m->task, x, m->task->n);
  if (!isfinite(value)) exit(EXIT_FAILURE);
  ++m->calls;
  if (value < m->best) m->best = value;
  for (j = 0; j < 3; ++j)
    if (!m->hit[j] && fabs(value) <= targets[j]) m->hit[j] = m->calls;
  return value;
}

static void fit_curvature(frame *axes, const member *pop, const int *order,
                          enum basis_mode mode, measurements *m)
{
  frame matrix = {0};
  const real_task *t = m->task;
  double anchor[D], h = .0005 * (t->hi - t->lo);
  int i, j;
  for (i = 0; i < (mode == MULTI ? 3 : 1); ++i) {
    for (j = 0; j < t->n; ++j) {
      double x = pop[order[i]].x[j];
      if (x < t->lo + 2*h) x = t->lo + 2*h;
      if (x > t->hi - 2*h) x = t->hi - 2*h;
      anchor[j] = x;
    }
    curvature(&matrix, anchor, t->n, h, mode == DIRECTIONAL, evaluate, m);
  }
  if (!estimate_frame(axes, &matrix, t->n)) exit(EXIT_FAILURE);
}

static void trial(const profile *cfg, const real_task *task, unsigned seed,
                  const rotation *rot, const experiment *study)
{
  member pop[N] = {0}, next[N], archive[2*N];
  member initial[N];
  checkpoint results[3] = {0};
  double start = rot && !study ? monotonic_seconds() : 0;
  frame axes = {0}, history = {0};
  double early_score = 0;
  int probes = 0;
  int stale = 0, restarts = 0, projected = 0;
  double rate[2] = {.5, .5};
  pair memory[H];
  int perm[N], order[N], slot = 0, size = 0, repairs = 0;
  int i, j, g;
  measurements m = {rot, task, 0, {0}, HUGE_VAL};
  random_seed(seed);
  for (i = 0; i < task->n; ++i) axes.row[i][i] = 1;
  if (study && study->basis == KNOWN) memcpy(axes.row, rot->q, sizeof(axes.row));
  for (i = 0; i < H; ++i) memory[i].f = memory[i].cr = .5;
  for (i = 0; i < N; ++i) {
    perm[i] = i;
    pop[i].params.f = cfg->f;
    pop[i].params.cr = cfg->cr;
    for (j = 0; j < task->n; ++j) {
      double u = random_rand() / 4294967296.0;
      pop[i].x[j] = task->lo == -task->hi ? task->hi*(2*u-1) :
                   task->lo + (task->hi-task->lo)*u;
      if (!rot) printf(j ? ",%.17g" : "%.17g", pop[i].x[j]);
    }
    if (!rot) putchar(i == N-1 ? '\n' : ' ');
  }
  if (rot) memcpy(initial, pop, sizeof(pop));
  for (g = 0; ; ++g) {
    int available = size, wins = 0;
    int attempts[2] = {0}, improved[2] = {0}, replace[N] = {0};
    double previous = m.best, prob = .5;
    successes s = {0};
    double f = 0, cr = 0;
    if (g && cfg->donor != RAND_ONE) {
      for (i = 0; i < N; ++i) {
        for (j = i; j && pop[order[j-1]].value > pop[i].value; --j)
          order[j] = order[j-1];
        order[j] = i;
      }
    }
    if (study && g) {
      if (g == 1 && study->basis >= DIRECTIONAL && study->basis <= MULTI) {
        fit_curvature(&axes, pop, order, study->basis, &m);
        probes = m.calls - N;
      }
      if (study->basis == STEPS && (g-1) % 10 == 0 &&
          !estimate_frame(&axes, &history, task->n)) exit(EXIT_FAILURE);
      if (study->basis == SWITCHING)
        prob = .1 + .8 * (rate[1]+.01) / (rate[0]+rate[1]+.02);
      if ((study->basis == COVARIANCE || study->basis == SWITCHING) &&
          (g-1) % 10 == 0) {
        const double *points[N];
        for (i = 0; i < N; ++i) points[i] = pop[i].x;
        if (!covariance_frame(&axes, points, N, task->n)) exit(EXIT_FAILURE);
      }
      if (study->recover && g == 101) early_score = alignment(&axes, rot, task->n);
      if (study->restart != NEVER && stale >= 50 && !m.hit[2]) {
        for (i = N/2; i < N; ++i) replace[order[i]] = 1;
        stale = 0;
        ++restarts;
      }
    }
    for (i = 0; i < N; ++i) {
      member child = pop[i];
      int use_frame = 0;
      if (g) {
        int count;
        if (replace[i]) {
          double width = task->hi - task->lo;
          for (j = 0; j < task->n; ++j)
            child.x[j] = study->restart == UNIFORM_BOX ? task->lo + width*uniform_open() :
                         pop[order[0]].x[j] + .05*width*random_unit_gaussian();
        } else {
          if (study) {
            use_frame = study->basis == SWITCHING ? uniform_open() < prob :
                        study->basis != ORIGINAL;
            ++attempts[use_frame];
            projected += use_frame;
          }
          child.params = sample(cfg->mode, child.params, memory);
          f += child.params.f;
          cr += child.params.cr;
          mutate(&child, pop, i, task->n, cfg->donor, perm, order, archive, available,
                 use_frame ? &axes : NULL);
        }
        count = real_clip(task, child.x);
        if (count < 0) exit(EXIT_FAILURE);
        repairs += count;
      }
      child.value = evaluate(child.x, &m);
      if (study && m.calls == 100000) break;
      next[i] = !g || replace[i] || child.value <= pop[i].value ? child : pop[i];
      if (g && !replace[i] && child.value < pop[i].value) {
        if (study && study->basis == STEPS)
          successful_step(&history, pop[i].x, child.x, task->n);
        ++improved[use_frame];
        ++wins;
        record(&s, child.params, cfg->mode == SHADE ? pop[i].value-child.value : 1);
        if (cfg->donor != RAND_ONE) archive[size++] = pop[i];
      }
    }
    if (study && m.calls == 100000) break;
    while (size > N) {
      int drop = random_int(size);
      --size;
      archive[drop] = archive[size];
    }
    update(cfg->mode, memory, &slot, s);
    memcpy(pop, next, sizeof(pop));
    if (study) {
      stale = m.best < previous ? 0 : stale + 1;
      for (i = 0; i < 2; ++i)
        if (attempts[i]) rate[i] = .8*rate[i] + .2*improved[i]/attempts[i];
      continue;
    }
    if (rot) {
      checkpoint point;
      point.calls = m.calls;
      point.hit = m.hit[2];
      point.best = m.best;
      point.elapsed = monotonic_seconds() - start;
      if (point.elapsed <= .05) results[0] = point;
      if (point.elapsed <= .10) results[1] = point;
      if (g == GENERATIONS) results[2] = point;
      if (g >= GENERATIONS && point.elapsed > .10) break;
    } else {
      if (g) printf("%d %.17g %.17g %.17g %d\n", m.calls, m.best, f/N, cr/N, wins);
      if (g == GENERATIONS) break;
    }
  }
  if (rot) {
    for (i = 0; i < N; ++i) {
      for (j = 0; j < task->n; ++j)
        printf(j ? ",%.17g" : "%.17g", initial[i].x[j]);
      putchar(i == N-1 ? '\n' : ' ');
    }
    if (study) {
      printf("%d %.17g %d %d %d %d %d %d", m.calls, m.best, m.hit[0], m.hit[1], m.hit[2],
             restarts, projected, repairs);
      if (study->recover)
        printf(" %d %.17g %.17g", probes, early_score, alignment(&axes, rot, task->n));
      putchar('\n');
      return;
    }
    for (i = 0; i < 3; ++i) {
      if (!results[i].calls) exit(EXIT_FAILURE);
      printf("%d %.17g %d %.17g\n", results[i].calls, results[i].best,
             results[i].hit, results[i].elapsed);
    }
    return;
  }
  printf("%d %.17g %d %d %d %d\n", m.calls, m.best, m.hit[0], m.hit[1], m.hit[2], repairs);
}

int main(int argc, char **argv)
{
  real_task task;
  size_t i;
  unsigned seed;
  char *end;
  rotation rot = {0};
  experiment study;
  int basis = argc == 7;
  int timed = argc == 6 && !strcmp(argv[5], "rotated");
  int ellipsoid = (timed || basis) && !strcmp(argv[1], "ellipsoid");
  if ((!timed && !basis && argc != 5) ||
      !real_init(&task, ellipsoid ? "sphere" : argv[1], atoi(argv[2]))) return EXIT_FAILURE;
  if (basis) {
    study.recover = !strcmp(argv[6], "recover");
    if (strcmp(argv[4], "jade") && strcmp(argv[4], "shade")) return EXIT_FAILURE;
    if (!strcmp(argv[5], "axes")) study.basis = ORIGINAL;
    else if (!strcmp(argv[5], "eigen")) study.basis = COVARIANCE;
    else if (!strcmp(argv[5], "switch")) study.basis = SWITCHING;
    else if (!strcmp(argv[5], "known")) study.basis = KNOWN;
    else if (study.recover && !strcmp(argv[5], "directional")) study.basis = DIRECTIONAL;
    else if (study.recover && !strcmp(argv[5], "hessian")) study.basis = HESSIAN;
    else if (study.recover && !strcmp(argv[5], "multi")) study.basis = MULTI;
    else if (study.recover && !strcmp(argv[5], "steps")) study.basis = STEPS;
    else return EXIT_FAILURE;
    if (study.recover || !strcmp(argv[6], "none")) study.restart = NEVER;
    else if (!strcmp(argv[6], "box")) study.restart = UNIFORM_BOX;
    else if (!strcmp(argv[6], "local")) study.restart = LOCAL;
    else return EXIT_FAILURE;
  }
  if ((timed || basis) && !read_rotation(&rot, &task, ellipsoid)) return EXIT_FAILURE;
  seed = (unsigned)strtoul(argv[3], &end, 10);
  if (!*argv[3] || *end) return EXIT_FAILURE;
  for (i = 0; i < sizeof(profiles)/sizeof(*profiles); ++i)
    if (!strcmp(argv[4], profiles[i].name)) {
      trial(&profiles[i], &task, seed, timed || basis ? &rot : NULL, basis ? &study : NULL);
      return fflush(stdout) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
  return EXIT_FAILURE;
}
