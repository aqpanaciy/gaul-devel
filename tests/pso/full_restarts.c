/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Paired public API comparison. Same landscapes as study.c. */
#include <gaul.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "line %d\n", __LINE__); exit(1); } } while (0)

typedef struct {
  int shifted;
  unsigned calls;
} trial;

static double evaluate(const double *x, size_t d, void *data)
{
  trial *t = data;
  size_t j;
  double value = 0, sum = 0, z[40];
  ++t->calls;
  for (j = 0; j < d; ++j) {
    REQUIRE(x[j] >= -5 && x[j] <= 5);
    if (!t->shifted) {
      double v = x[j]*100;
      value += 418.9828872724337-v*sin(sqrt(fabs(v)));
    } else {
      z[j] = x[j]-(j%2 ? -1.25 : 1.25);
      sum += z[j];
    }
  }
  if (!t->shifted) return fmax(0, value);
  for (j = 0; j < d; ++j) {
    double v = z[j]-2*sum/d;
    if (!j) v = -v;
    value += v*v+10*(1-cos(6.283185307179586*v));
  }
  return value;
}

int main(int argc, char **argv)
{
  const char *names[] = {"none", "partial", "elite", "jump"};
  double lo[40], hi[40], point[40];
  int j, d, f, g, mode;
  REQUIRE(argc == 2);
  for (j = 0; j < 40; ++j) { lo[j] = -5; hi[j] = 5; }
  for (d = 20; d <= 40; d += 20)
    for (f = 0; f < 2; ++f)
      for (g = 0; g < 2; ++g) {
        double initial = 0;
        for (mode = 0; mode < 4; ++mode) {
          ga_pso_options o;
          ga_pso_context *c;
          ga_pso_result r;
          uint64_t probes, accepted;
          trial t = {f, 0};
          REQUIRE(ga_pso_defaults(&o, GA_PSO_SELECTED) == GA_PSO_OK);
          o.seed = (uint32_t)atoi(argv[1]);
          o.generator = (ga_pso_generator)g;
          o.restart = (ga_pso_restart)mode;
          REQUIRE(ga_pso_create(&c, d, lo, hi, evaluate, &t, &o) == GA_PSO_OK);
          if (mode >= 2)
            REQUIRE(ga_pso_set_restart_limits(c, 10000, 1e-6, mode == 3 ? 2000 : 0) == GA_PSO_OK);
          REQUIRE(ga_pso_run(c, 10000) == GA_PSO_OK);
          REQUIRE(ga_pso_get_result(c, &r, point, d) == GA_PSO_OK);
          if (!mode) initial = r.best_value;
          if (mode >= 2) REQUIRE(initial == r.best_value);
          REQUIRE(ga_pso_run(c, 490000) == GA_PSO_OK);
          REQUIRE(ga_pso_get_result(c, &r, point, d) == GA_PSO_OK);
          REQUIRE(ga_pso_get_jump_counts(c, &probes, &accepted) == GA_PSO_OK);
          REQUIRE(r.evaluations == 500000 && t.calls == 500000 && accepted <= probes);
          printf("%s,%d,%s,%u,%s,%.17g,%u,%u,%u,%u,%u\n",
                 f ? "shifted" : "schwefel", d, g ? "mt19937" : "builtin",
                 (unsigned)o.seed, names[mode], r.best_value, t.calls, (unsigned)r.restarts,
                 (unsigned)r.replacements, (unsigned)probes, (unsigned)accepted);
          ga_pso_destroy(c);
        }
      }
  return 0;
}
