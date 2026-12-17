/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Replay the fixed-budget Classic study through the public API. */
#include <gaul.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  int sphere, calls, hit;
} history;

static double score(const double *x, size_t d, void *userdata)
{
  history *h = userdata;
  double value = 0;
  size_t i;
  for (i = 0; i < d; ++i) {
    if (h->sphere) value += x[i]*x[i];
    else if (i+1 < d) {
      double a = x[i+1]-x[i]*x[i], b = 1-x[i];
      value += 100*a*a + b*b;
    }
  }
  ++h->calls;
  if (!h->hit && value <= 1e-6) h->hit = h->calls;
  return value;
}

static int replay(char *line, unsigned char seen[2][4][30])
{
  char function[24], method[8];
  double lo[20], hi[20], point[20], best[4];
  int d, seed, hit, calls, i, axis;
  const int dimensions[] = {2, 5, 10, 20};
  const int budgets[] = {40, 1960, 8000, 10000};
  history h = {0};
  ga_pso_options opt;
  ga_pso_context *c;
  ga_pso_result result;
  char *p;
  if (sscanf(line, "%23[^,],%d,%d,%7[^,],%lf,%lf,%lf,%lf,%d,%d",
             function, &d, &seed, method, best, best+1, best+2, best+3,
             &hit, &calls) != 10) return -1;
  if (!strcmp(method, "de")) return 0;
  if (strcmp(method, "pso") || d < 1 || d > 20 || calls != 20000) return -1;
  h.sphere = !strcmp(function, "sphere");
  if (!h.sphere && strcmp(function, "rosenbrock")) return -1;
  for (axis = 0; axis < 4 && dimensions[axis] != d; ++axis) {}
  if (axis == 4 || seed < 0 || seed >= 30 || seen[h.sphere][axis][seed]) return -1;
  seen[h.sphere][axis][seed] = 1;
  for (i = 0; i < d; ++i) {
    lo[i] = -5;
    hi[i] = 5;
  }
  if (ga_pso_defaults(&opt, GA_PSO_CLASSIC) != GA_PSO_OK) return -1;
  opt.generator = GA_PSO_MT19937;
  opt.seed = seed;
  if (ga_pso_create(&c, d, lo, hi, score, &h, &opt) != GA_PSO_OK) return -1;
  for (i = 0; i < 4; ++i)
    if (ga_pso_run(c, budgets[i]) != GA_PSO_OK ||
        ga_pso_get_result(c, &result, point, d) != GA_PSO_OK ||
        result.evaluations != (uint64_t)h.calls || result.best_value != best[i]) break;
  ga_pso_destroy(c);
  if (i != 4 || h.hit != hit || h.calls != calls) return -1;
  p = strrchr(line, ',');
  if (!p) return -1;
  ++p;
  for (i = 0; i < d; ++i) {
    char *end;
    double expected = strtod(p, &end);
    if (p == end || point[i] != expected) return -1;
    p = end;
  }
  while (isspace((unsigned char)*p)) ++p;
  return *p ? -1 : 1;
}

int main(int argc, char **argv)
{
  char line[2048];
  unsigned char seen[2][4][30] = {0};
  int count = 0, row = 1;
  FILE *fp = argc == 2 ? fopen(argv[1], "r") : NULL;
  if (!fp || !fgets(line, sizeof(line), fp)) return 1;
  while (fgets(line, sizeof(line), fp)) {
    int status = replay(line, seen);
    ++row;
    if (status < 0) {
      fprintf(stderr, "PSO replay mismatch at row %d\n", row);
      fclose(fp);
      return 1;
    }
    count += status;
  }
  fclose(fp);
  printf("%d PSO trajectories reproduced\n", count);
  return count == 240 ? 0 : 1;
}
