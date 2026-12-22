/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Compile the real implementations privately to reach allocation and
 * counter limits without adding fault injection to the library ABI. */
#include "gaul/gaul_util.h"
#undef GAULFUNC
#define GAULFUNC
#include "gaul.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "PSO failure test line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

static unsigned attempts, fail_at, live, calls, reports;

static void *allocate(size_t n, size_t size, int clear)
{
  void *p;
  if (++attempts == fail_at) return NULL;
  p = clear ? calloc(n, size) : malloc(size);
  CHECK(p);
  ++live;
  return p;
}

static void release(void *p)
{
  if (p) {
    CHECK(live);
    --live;
    free(p);
  }
}

#define malloc(size) allocate(1, (size), 0)
#define calloc(n, size) allocate((n), (size), 1)
#define free(p) release(p)
#include "../../util/mt19937.c"
#include "../../src/ga_local.c"
#include "../../src/ga_pso.c"
#undef free
#undef calloc
#undef malloc

static double score(const double *x, size_t d, void *data)
{
  (void)data;
  CHECK(d == 1 && *x >= 0 && *x <= 1);
  return -(double)++calls;
}

static int progress(const ga_pso_result *r, void *data)
{
  (void)data;
  CHECK(r->best_value == -(double)calls);
  ++reports;
  return 1;
}

static void exercise(ga_pso_generator generator)
{
  const double lo = 0, hi = 1;
  ga_pso_options opt;
  ga_pso_context *c, sentinel;
  ga_pso_result r;
  double x, saved;
  unsigned allocations;

  CHECK(ga_pso_defaults(&opt, GA_PSO_CLASSIC) == GA_PSO_OK);
  opt.generator = generator;
  opt.progress = progress;
  opt.particles = 2;
  attempts = fail_at = calls = reports = 0;
  CHECK(ga_pso_create(&c, 1, &lo, &hi, score, NULL, &opt) == GA_PSO_OK);
  allocations = attempts;
  CHECK(allocations && live);
  ga_pso_destroy(c);
  CHECK(!live);
  for (fail_at = 1; fail_at <= allocations; ++fail_at) {
    attempts = 0;
    c = &sentinel;
    CHECK(ga_pso_create(&c, 1, &lo, &hi, score, NULL, &opt) == GA_PSO_NO_MEMORY);
    CHECK(!c && !live && !calls && !reports);
  }

  /* Keep the next allocation armed while driving the recovered swarm. */
  attempts = 0;
  CHECK(ga_pso_create(&c, 1, &lo, &hi, score, NULL, &opt) == GA_PSO_OK);
  CHECK(ga_pso_step(c) == GA_PSO_OK);
  c->result.evaluations = UINT64_MAX-1;
  CHECK(ga_pso_run(c, 1) == GA_PSO_OK);
  CHECK(ga_pso_get_result(c, &r, &saved, 1) == GA_PSO_OK);
  CHECK(r.evaluations == UINT64_MAX && r.best_evaluation == UINT64_MAX);
  CHECK(ga_pso_run(c, 0) == GA_PSO_OK);
  CHECK(ga_pso_step(c) == GA_PSO_OVERFLOW);
  CHECK(ga_pso_run(c, 0) == GA_PSO_OVERFLOW);
  CHECK(ga_pso_run(c, UINT64_MAX) == GA_PSO_OVERFLOW);
  CHECK(ga_pso_get_result(c, &r, &x, 1) == GA_PSO_OK);
  CHECK(x == saved && r.best_value == -3 && !r.sweeps);
  CHECK(r.evaluations == UINT64_MAX && r.best_evaluation == UINT64_MAX);
  CHECK(calls == 3 && reports == 3 && attempts == allocations);
  ga_pso_destroy(c);
  CHECK(!live);
}

static void local_failures(ga_local_method method)
{
  const double lo = 0, hi = 1;
  ga_local_options o = {0};
  ga_local_context *s;
  ga_pso_context *c;
  ga_local_context *saved;
  unsigned allocations;
  o.generator = GA_PSO_MT19937;
  attempts = fail_at = calls = 0;
  CHECK(ga_local_create(&s, SIZE_MAX, &lo, &hi, &lo, method, 0.1,
                        score, NULL, &o) == GA_PSO_OVERFLOW);
  CHECK(!s && !attempts);
  CHECK(ga_local_create(&s, 1, &lo, &hi, &lo, method, 0.1,
                        score, NULL, &o) == GA_PSO_OK);
  allocations = attempts;
  s->own.evaluations = UINT64_MAX;
  CHECK(ga_local_run(s, 1) == GA_PSO_OVERFLOW && !calls);
  ga_local_destroy(s);
  for (fail_at = 1; fail_at <= allocations; ++fail_at) {
    attempts = 0;
    CHECK(ga_local_create(&s, 1, &lo, &hi, &lo, method, 0.1,
                          score, NULL, &o) == GA_PSO_NO_MEMORY);
    CHECK(!s && !live && !calls);
  }
  fail_at = 0;
  CHECK(ga_pso_create(&c, 1, &lo, &hi, score, NULL, NULL) == GA_PSO_OK);
  CHECK(ga_pso_step(c) == GA_PSO_OK);
  CHECK(ga_pso_refine(c, method, 0.1, 1) == GA_PSO_OK);
  saved = c->local;
  fail_at = attempts+2;
  CHECK(ga_pso_refine(c, method, 0.2, 1) == GA_PSO_NO_MEMORY);
  CHECK(c->local == saved && calls == 41);
  CHECK(ga_pso_refine(c, method, 0.1, 1) == GA_PSO_OK && calls == 42);
  c->result.evaluations = UINT64_MAX;
  CHECK(ga_pso_refine(c, method, 0.1, 1) == GA_PSO_OVERFLOW);
  CHECK(ga_pso_step(c) == GA_PSO_OVERFLOW && calls == 42);
  ga_pso_destroy(c);
  CHECK(!live);
}

int main(void)
{
  exercise(GA_PSO_BUILTIN);
  exercise(GA_PSO_MT19937);
  local_failures(GA_LOCAL_HILL);
  local_failures(GA_LOCAL_SIMPLEX);
  return 0;
}
