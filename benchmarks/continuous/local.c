/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Independent local starts with a hard cap on actual objective calls. */
#include <gaul.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tasks.h"

enum { DIM = 20, BLOCK = 10000, LIMIT = 100000 };

typedef struct {
  real_task task;
  int hill, trace, calls, cap, skipped, hit[3], axis;
  int direction[DIM], failures[DIM];
  double step[DIM], best, point[DIM];
} search;

/* GAiteration_hook has no userdata. One solver runs in each process. */
static search *active;

static boolean proceed(int iteration, entity *item)
{
  (void)iteration;
  (void)item;
  return active->calls < active->cap;
}

static boolean move_axis(population *pop, entity *parent, entity *child,
                         int chromosome, int axis)
{
  search *s = ga_population_get_data(pop);
  double *x = child->chromosome[chromosome];
  memcpy(x, parent->chromosome[chromosome], sizeof(double)*s->task.n);
  s->axis = axis;
  x[axis] += s->direction[axis]*s->step[axis];
  return TRUE;
}

static void vector(const double *x, int n)
{
  int i;
  for (i = 0; i < n; ++i) printf(i ? ",%.17g" : "%.17g", x[i]);
}

static boolean score(population *pop, entity *item)
{
  static const double targets[] = {1e-2, 1e-4, 1e-6};
  search *s = ga_population_get_data(pop);
  double *x = item->chromosome[0], value;
  int i;
  /* Simplex can finish a batch after the last permitted evaluation. */
  if (s->calls == s->cap) {
    ++s->skipped;
    item->fitness = -DBL_MAX;
    return FALSE;
  }
  if (real_clip(&s->task, x) < 0) exit(EXIT_FAILURE);
  value = real_value(&s->task, x, s->task.n);
  if (!isfinite(value)) exit(EXIT_FAILURE);
  item->fitness = -value;
  ++s->calls;
  if (s->trace) {
    printf("probe %.17g ", value);
    vector(x, s->task.n);
    putchar('\n');
  }
  for (i = 0; i < 3; ++i)
    if (!s->hit[i] && fabs(value) <= targets[i]) s->hit[i] = s->calls;
  if (s->hill && s->calls > 1) {
    int a = s->axis;
    if (value < s->best) {
      s->failures[a] = 0;
      s->step[a] = fmin(1.0, s->step[a]*1.2);
    } else {
      s->direction[a] *= -1;
      if (++s->failures[a] == 2) {
        s->failures[a] = 0;
        s->step[a] = fmax(1e-10, s->step[a]*0.5);
      }
    }
  }
  if (value < s->best) {
    s->best = value;
    memcpy(s->point, x, s->task.n*sizeof(double));
  }
  return TRUE;
}

static void solve(search *s, const double *point)
{
  int i, n = s->task.n;
  population *pop;
  entity *start;
  active = s;
  s->best = DBL_MAX;
  for (i = 0; i < n; ++i) {
    s->step[i] = 0.1;
    s->direction[i] = 1;
  }
  pop = ga_genesis_double(32, 1, n, NULL, proceed, NULL, NULL, score,
                          NULL, NULL, NULL, NULL, NULL, NULL, NULL, s);
  if (!pop) exit(EXIT_FAILURE);
  start = ga_get_free_entity(pop);
  memcpy(start->chromosome[0], point, n*sizeof(double));
  start->fitness = GA_MIN_FITNESS;
  if (s->hill) {
    ga_population_set_hillclimbing_parameters(pop, move_axis);
    ga_next_ascent_hillclimbing(pop, start, s->cap);
  } else {
    ga_population_set_simplex_parameters(pop, n, 0.1, NULL, NULL);
    ga_simplex_double(pop, start, s->cap);
  }
  ga_extinction(pop);
  active = NULL;
  if (s->calls != s->cap || (s->hill && s->skipped)) exit(EXIT_FAILURE);
  printf("block %d %d %d %d %d %.17g ", s->calls, s->skipped,
         s->hit[0], s->hit[1], s->hit[2], s->best);
  vector(s->point, n);
  putchar('\n');
}

static int number(const char *arg)
{
  char *end;
  long value = strtol(arg, &end, 10);
  if (!*arg || *end || value < 0 || value > 2147483646L) exit(EXIT_FAILURE);
  return (int)value;
}

int main(int argc, char **argv)
{
  real_task task;
  double pool[100][DIM];
  int i, j, budget, hill, trace = 0, block = BLOCK;
  if (argc < 6) return EXIT_FAILURE;
  for (i = 6; i < argc; ++i) {
    if (!strcmp(argv[i], "--trace")) trace = 1;
    else if (!strcmp(argv[i], "--single")) block = LIMIT;
    else return EXIT_FAILURE;
  }
  if (!real_init(&task, argv[1], number(argv[2]))) return EXIT_FAILURE;
  hill = !strcmp(argv[3], "hill");
  if (!hill && strcmp(argv[3], "simplex")) return EXIT_FAILURE;
  budget = number(argv[5]);
  if (budget > LIMIT) return EXIT_FAILURE;
  random_seed(number(argv[4]));
  /* Match runner/real.c without scoring or sorting any of these points. */
  for (i = 0; i < 100; ++i) {
    for (j = 0; j < task.n; ++j) {
      double u = random_rand()/4294967296.0;
      pool[i][j] = task.lo == -task.hi ? task.hi*(2*u-1) : task.lo+(task.hi-task.lo)*u;
    }
    if (i) putchar(' ');
    vector(pool[i], task.n);
  }
  putchar('\n');
  for (i = 0; budget; ++i) {
    search s = {0};
    s.task = task;
    s.hill = hill;
    s.trace = trace;
    s.cap = budget < block ? budget : block;
    solve(&s, pool[i]);
    budget -= s.calls;
  }
  return EXIT_SUCCESS;
}
