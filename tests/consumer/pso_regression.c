/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Negating the objective and reversing direction must preserve every move. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "PSO regression line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

enum { DIM = 3, LIMIT = 20000 };
static const double lo[] = {-4, 1, -64}, hi[] = {4, 2, 64};
static const double optimum[] = {1, 1.25, -16};
static const double tolerance = 1e-10;

typedef struct {
  int sign;
  size_t calls, best_call;
  double last[DIM], best[DIM], error;
} trace;

static double loss(const double *x)
{
  double sum = 0;
  size_t j;
  for (j = 0; j < DIM; ++j) {
    double delta = (x[j]-optimum[j])/(hi[j]-lo[j]);
    CHECK(x[j] >= lo[j] && x[j] <= hi[j]);
    sum += (j+1)*delta*delta;
  }
  return sum;
}

static double objective(const double *x, size_t d, void *data)
{
  trace *t = data;
  double error;
  CHECK(d == DIM);
  error = loss(x);
  memcpy(t->last, x, sizeof(t->last));
  if (++t->calls == 1 || error < t->error) {
    t->error = error;
    t->best_call = t->calls;
    memcpy(t->best, x, sizeof(t->best));
  }
  return t->sign*error;
}

static void trial(ga_pso_profile profile, ga_pso_generator generator,
                  ga_pso_boundary boundary)
{
  ga_pso_options o;
  ga_pso_context *c[2];
  trace t[2] = {0};
  size_t i, n;
  CHECK(ga_pso_defaults(&o, profile) == GA_PSO_OK);
  o.generator = generator;
  o.boundary = boundary;
  o.seed = 42;
  o.use_target = 1;
  for (i = 0; i < 2; ++i) {
    t[i].sign = i ? -1 : 1;
    o.direction = i ? GA_PSO_MAXIMIZE : GA_PSO_MINIMIZE;
    o.target = t[i].sign*tolerance;
    CHECK(ga_pso_create(&c[i], DIM, lo, hi, objective, &t[i], &o) == GA_PSO_OK);
  }

  for (n = 1; n <= LIMIT; ++n) {
    for (i = 0; i < 2; ++i) {
      ga_pso_result r;
      double x[DIM+1] = {0, 0, 0, 123};
      ga_pso_status status = ga_pso_run(c[i], 1);
      int hit = t[i].error <= tolerance;
      CHECK(t[i].calls == n && status == (hit ? GA_PSO_TARGET : GA_PSO_OK));
      CHECK(ga_pso_get_result(c[i], &r, x, DIM+1) == GA_PSO_OK);
      CHECK(x[DIM] == 123 && !memcmp(x, t[i].best, sizeof(t[i].best)));
      CHECK(r.best_value == t[i].sign*loss(x));
      CHECK(r.evaluations == n && r.best_evaluation == t[i].best_call);
      CHECK(r.sweeps == (n < o.particles ? 0 : n/o.particles-1));
      CHECK(r.first_hit == (hit ? n : 0) && !r.restarts && !r.replacements);
    }
    CHECK(!memcmp(t[0].last, t[1].last, sizeof(t[0].last)));
    if (t[0].error <= tolerance) break;
  }
  CHECK(n > o.particles && n <= LIMIT);
  for (i = 0; i < 2; ++i) {
    CHECK(ga_pso_step(c[i]) == GA_PSO_TARGET && t[i].calls == n);
    ga_pso_destroy(c[i]);
  }
}

int main(void)
{
  int p, g, b;
  for (p = 0; p < 2; ++p)
    for (g = 0; g < 2; ++g)
      for (b = 0; b < 2; ++b)
        trial(p ? GA_PSO_SELECTED : GA_PSO_CLASSIC,
              g ? GA_PSO_MT19937 : GA_PSO_BUILTIN,
              b ? GA_PSO_REFLECT : GA_PSO_CLAMP);
  return 0;
}
