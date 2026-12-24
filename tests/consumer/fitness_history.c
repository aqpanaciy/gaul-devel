/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "Fitness history line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

static void sequences(void)
{
  const double values[] = {4, 2, 2, 6};
  const double online[] = {4, 3, 8.0/3, 3.5};
  const double low[] = {4, 3, 8.0/3, 2.5};
  const double high[] = {4, 4, 4, 4.5};
  ga_fitness_history min_history, max_history;
  int i;
  CHECK(ga_fitness_history_reset(&min_history, GA_STATS_MINIMIZE));
  CHECK(ga_fitness_history_reset(&max_history, GA_STATS_MAXIMIZE));
  for (i = 0; i < 4; ++i) {
    CHECK(ga_fitness_history_record(&min_history, 1, values[i]));
    CHECK(ga_fitness_history_record(&max_history, 1, values[i]));
    CHECK(min_history.samples == (uint64_t)i+1 && max_history.samples == min_history.samples);
    CHECK(min_history.online == online[i] && max_history.online == online[i]);
    CHECK(min_history.offline == low[i] && max_history.offline == high[i]);
  }
  CHECK(min_history.best == 2 && max_history.best == 6);

  /* Same values in reverse order. Only the prefix records change. */
  CHECK(ga_fitness_history_reset(&min_history, GA_STATS_MINIMIZE));
  CHECK(ga_fitness_history_reset(&max_history, GA_STATS_MAXIMIZE));
  for (i = 3; i >= 0; --i) {
    CHECK(ga_fitness_history_record(&min_history, 1, values[i]));
    CHECK(ga_fitness_history_record(&max_history, 1, values[i]));
  }
  CHECK(min_history.online == 3.5 && max_history.online == 3.5);
  CHECK(min_history.offline == 3 && max_history.offline == 6);
}

static void limits(void)
{
  ga_fitness_history h = {0};
  CHECK(!ga_fitness_history_reset(NULL, GA_STATS_MINIMIZE));
  CHECK(!ga_fitness_history_record(NULL, 1, 0));
  CHECK(!ga_fitness_history_record(&h, 1, 0));
  CHECK(ga_fitness_history_reset(&h, GA_STATS_MAXIMIZE));
  CHECK(ga_fitness_history_record(&h, 0, 100));
  CHECK(ga_fitness_history_record(&h, 1, NAN));
  CHECK(!h.samples && h.failures == 2);
  CHECK(ga_fitness_history_record(&h, 1, -3));
  CHECK(ga_fitness_history_record(&h, 1, INFINITY));
  CHECK(ga_fitness_history_record(&h, 1, -INFINITY));
  CHECK(ga_fitness_history_record(&h, 0, NAN));
  CHECK(!ga_fitness_history_reset(&h, (ga_stats_direction)0));
  CHECK(!ga_fitness_history_record(&h, 2, 0));
  CHECK(h.direction == GA_STATS_MAXIMIZE && h.samples == 1 && h.failures == 5);
  CHECK(h.online == -3 && h.best == -3 && h.offline == -3);
  CHECK(ga_fitness_history_record(&h, 1, -7));
  CHECK(h.online == -5 && h.offline == -3);
  CHECK(ga_fitness_history_reset(&h, GA_STATS_MINIMIZE));
  CHECK(!h.samples && !h.failures && !h.best && !h.online && !h.offline);
  CHECK(ga_fitness_history_record(&h, 1, -DBL_MAX));
  CHECK(ga_fitness_history_record(&h, 1, DBL_MAX));
  CHECK(h.best == -DBL_MAX && h.offline == -DBL_MAX && h.online == 0);
  h.samples = h.failures = UINT64_MAX;
  CHECK(!ga_fitness_history_record(&h, 1, 10));
  CHECK(!ga_fitness_history_record(&h, 0, 0));
  CHECK(h.samples == UINT64_MAX && h.failures == UINT64_MAX && h.online == 0);
}

typedef struct {
  ga_fitness_history *history;
  unsigned calls;
} observer;

static boolean evaluate(population *pop, entity *item)
{
  observer *o = ga_population_get_data(pop);
  double x = ((double *)item->chromosome[0])[0];
  double loss = x*x;
  int ok = ++o->calls != 3;
  if (o->history) CHECK(ga_fitness_history_record(o->history, ok, loss));
  if (ok) item->fitness = -loss;
  return ok;
}

/* Re-evaluate the same entity, including a failure. Compare the observed
 * and unobserved paths, including the next draw from the global stream. */
static unsigned exercise(ga_fitness_history *history)
{
  observer o = {history, 0};
  population *pop;
  entity *item;
  double *x;
  random_seed(861);
  pop = ga_genesis_double(4, 1, 1, NULL, NULL, NULL, NULL, evaluate,
                          NULL, NULL, NULL, NULL, NULL, NULL, NULL, &o);
  CHECK(pop);
  item = ga_get_free_entity(pop);
  x = item->chromosome[0];
  *x = 2;
  CHECK(ga_entity_evaluate(pop, item) == -4);
  *x = 3;
  CHECK(ga_entity_evaluate(pop, item) == -9);
  CHECK(ga_entity_evaluate(pop, item) == GA_MIN_FITNESS);
  *x = 1;
  CHECK(ga_entity_evaluate(pop, item) == -1);
  CHECK(o.calls == 4 && pop->size == 1 && ga_get_entity_from_rank(pop, 0) == item && *x == 1);
  ga_extinction(pop);
  return random_rand();
}

int main(void)
{
  ga_fitness_history h;
  unsigned next;
  sequences();
  limits();
  CHECK(!random_isinit());
  next = exercise(NULL);
  CHECK(ga_fitness_history_reset(&h, GA_STATS_MINIMIZE));
  CHECK(exercise(&h) == next);
  CHECK(h.samples == 3 && h.failures == 1 && h.best == 1);
  CHECK(fabs(h.online-14.0/3) < 1e-14 && h.offline == 3);
  return 0;
}
