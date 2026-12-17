/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "PSO line %d\n", __LINE__); return 1; } } while (0)

typedef struct {
  size_t calls, cancel, fail;
  double first;
} probe;

static double sphere(const double *x, size_t d, void *data)
{
  size_t j;
  double sum = 0;
  probe *p = data;
  if (!p->calls) p->first = x[0];
  if (++p->calls == p->fail) return NAN;
  for (j = 0; j < d; ++j) {
    if (!(x[j] >= -5 && x[j] <= 5)) return NAN;
    sum += x[j]*x[j];
  }
  return sum;
}

static int progress(const ga_pso_result *result, void *data)
{
  probe *p = data;
  return result->evaluations != p->cancel;
}

static double flat(const double *x, size_t d, void *data)
{
  (void)x;
  (void)d;
  (void)data;
  return -1;
}

int main(void)
{
  double lo[65], hi[65], x[65], y[65];
  ga_pso_context *a, *b;
  ga_pso_options o;
  ga_pso_result r, s;
  probe p = {0}, q = {0};
  size_t i;
  unsigned int word, next;
  for (i = 0; i < 65; ++i) {
    lo[i] = -5;
    hi[i] = 5;
  }
  CHECK(ga_pso_defaults(&o, GA_PSO_CLASSIC) == GA_PSO_OK);
  CHECK(o.particles == 40 && o.generator == GA_PSO_BUILTIN);
  o.generator = GA_PSO_MT19937;
  CHECK(ga_pso_create(&a, 2, lo, hi, sphere, &p, &o) == GA_PSO_OK);
  CHECK(!p.calls && ga_pso_get_result(a, &r, x, 2) == GA_PSO_EMPTY);
  CHECK(ga_pso_run(a, 0) == GA_PSO_OK && !p.calls);
  CHECK(ga_pso_run(a, 7) == GA_PSO_OK && p.calls == 7);
  CHECK(ga_pso_step(a) == GA_PSO_OK && p.calls == 40);
  CHECK(ga_pso_get_result(a, &r, x, 2) == GA_PSO_OK && !r.sweeps);
  /* Classic Sphere, seed 0, from docs/pso/runs.csv. */
  CHECK(fabs(r.best_value-0.66059987224758587) < 1e-14);
  CHECK(ga_pso_run(a, 1960) == GA_PSO_OK);
  CHECK(ga_pso_get_result(a, &r, x, 2) == GA_PSO_OK && r.sweeps == 49);
  CHECK(fabs(r.best_value-4.8392973837066006e-08) < 1e-16);
  ga_pso_destroy(a);

  CHECK(ga_pso_defaults(&o, GA_PSO_SELECTED) == GA_PSO_OK);
  o.seed = 1234;
  o.boundary = GA_PSO_REFLECT;
  o.progress = progress;
  random_seed(o.seed);
  word = random_rand();
  next = random_rand();
  random_seed(o.seed);
  CHECK(random_rand() == word);
  p.calls = 0;
  p.cancel = 23;
  CHECK(ga_pso_create(&a, 65, lo, hi, sphere, &p, &o) == GA_PSO_OK);
  CHECK(ga_pso_create(&b, 65, lo, hi, sphere, &q, &o) == GA_PSO_OK);
  CHECK(ga_pso_run(a, 200) == GA_PSO_CANCELLED && p.calls == 23);
  CHECK(p.first == 5*(2*(word/4294967296.0)-1));
  CHECK(ga_pso_run(b, 203) == GA_PSO_OK);
  CHECK(ga_pso_step(a) == GA_PSO_OK && p.calls == 40);
  CHECK(ga_pso_run(a, 163) == GA_PSO_OK);
  CHECK(ga_pso_get_result(a, &r, x, 65) == GA_PSO_OK);
  CHECK(ga_pso_get_result(b, &s, y, 65) == GA_PSO_OK);
  CHECK(r.evaluations == 203 && r.sweeps == 9 && r.best_value == s.best_value);
  CHECK(!memcmp(x, y, sizeof(x)) && random_rand() == next);
  ga_pso_destroy(a);
  ga_pso_destroy(b);

  o.progress = NULL;
  o.direction = GA_PSO_MAXIMIZE;
  o.target = -1;
  o.use_target = 1;
  CHECK(ga_pso_create(&a, 1, lo, hi, flat, NULL, &o) == GA_PSO_OK);
  CHECK(ga_pso_step(a) == GA_PSO_TARGET && ga_pso_run(a, 4) == GA_PSO_TARGET);
  CHECK(ga_pso_get_result(a, &r, x, 1) == GA_PSO_OK && r.first_hit == 1);
  ga_pso_destroy(a);

  o.use_target = 0;
  o.restart = GA_PSO_PARTIAL;
  o.particles = 8;
  o.inertia = o.cognitive = 0;
  o.social = 1;
  o.velocity_limit = 1;
  CHECK(ga_pso_create(&a, 1, lo, hi, flat, NULL, &o) == GA_PSO_OK);
  CHECK(ga_pso_run(a, 810) == GA_PSO_OK);
  CHECK(ga_pso_get_result(a, &r, x, 1) == GA_PSO_OK && r.replacements == 1);
  CHECK(ga_pso_step(a) == GA_PSO_OK);
  CHECK(ga_pso_get_result(a, &r, x, 1) == GA_PSO_OK && r.replacements == 2);
  CHECK(r.restarts == 1 && r.best_evaluation == 1 && r.evaluations == 816);
  ga_pso_destroy(a);

  p.calls = 0;
  p.fail = 2;
  CHECK(ga_pso_create(&a, 1, lo, hi, sphere, &p, NULL) == GA_PSO_OK);
  CHECK(ga_pso_step(a) == GA_PSO_BAD_SCORE && ga_pso_step(a) == GA_PSO_BAD_SCORE);
  CHECK(ga_pso_get_result(a, &r, x, 1) == GA_PSO_OK && r.evaluations == 2);
  ga_pso_destroy(a);
  CHECK(ga_pso_create(&a, SIZE_MAX, lo, hi, sphere, &p, NULL) == GA_PSO_OVERFLOW && !a);
  CHECK(ga_pso_create(&a, 1, hi, lo, sphere, &p, NULL) == GA_PSO_INVALID && !a);
  ga_pso_destroy(NULL);
  return 0;
}
