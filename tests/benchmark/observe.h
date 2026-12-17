/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Included only in disposable copies of the 0.1852 examples. */
#include <math.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int nonfinite, first_bad, extreme;
static int calls, gradients, hit[3], last_trace;
static double best, limit[3];
static char point[256];
static FILE *record;
static struct timespec start;

static void begin_trial(void)
{
  record = fopen("trial.csv", "w");
  if (!record) exit(2);
  limit[0] = atof(getenv("GOAL"));
  limit[1] = atof(getenv("MEDIUM"));
  limit[2] = atof(getenv("LOOSE"));
  if (clock_gettime(CLOCK_MONOTONIC, &start)) exit(2);
}

#if BINARY
static int bit(entity *e, int j)
{
#if PACKED
  return ga_bit_get(e->chromosome[0], j);
#else
  return ((boolean *)e->chromosome[0])[j] != 0;
#endif
}
#endif

static void checkpoint(void)
{
  if (calls != last_trace)
    fprintf(record, "trace,%d,%.17g,%s\n", calls, best, point);
  last_trace = calls;
}

static void finish_trial(population *pop)
{
  struct timespec end;
  if (!calls || clock_gettime(CLOCK_MONOTONIC, &end)) exit(2);
  checkpoint();
  fprintf(record, "end,%d,%d,%d,%d,%d,%.9f,", calls, hit[0], hit[1], hit[2],
          gradients, end.tv_sec-start.tv_sec + (end.tv_nsec-start.tv_nsec)*1e-9);
  if (pop) {
    int n = ga_population_get_size(pop);
    fprintf(record, "%d,", n);
#if POPULATION
    double sum = 0;
    if (n < 2) exit(2);
#if BINARY
    for (int j = 0; j < DIM; ++j) {
      int ones = 0;
      for (int i = 0; i < n; ++i) ones += bit(ga_get_entity_from_rank(pop,i), j);
      sum += ones*(n-ones);
    }
    sum /= DIM;
#else
    for (int i = 0; i < n; ++i) {
      double *a = ga_get_entity_from_rank(pop,i)->chromosome[0];
      for (int k = 0; k < i; ++k) {
        double *b = ga_get_entity_from_rank(pop,k)->chromosome[0];
        double d = 0;
        for (int j = 0; j < DIM; ++j) d += (a[j]-b[j])*(a[j]-b[j]);
        sum += sqrt(d/DIM)/2;
      }
    }
#endif
    fprintf(record, "%.17g", 2*sum/n/(n-1));
#endif
  } else fputc(',', record);
  fprintf(record, ",%d,%d,%d\n", nonfinite, first_bad, extreme);
  if (ferror(record) || fclose(record)) exit(2);
}

static boolean observed(population *pop, entity *e)
{
  /* Refuse the next call rather than score beyond the declared cap.
   * Each trial owns its process. No survivor set exists mid-generation. */
  if (calls == CAP) {
    finish_trial(NULL);
    exit(0);
  }
  ++calls;
  if (!OBJECTIVE(pop, e)) exit(3);
  if (!isfinite(e->fitness)) {
    if (calls == 1) exit(3);
    if (!nonfinite++) first_bad = calls;
#if !BINARY
    double *bad = e->chromosome[0];
    for (int j = 0; j < DIM; ++j) {
      if (bad[j] == DBL_MAX) {
        ++extreme;
        break;
      }
    }
#endif
    /* Preserve the original callback outcome and flag the entire run. */
    if (calls % 1000 == 0) checkpoint();
    return TRUE;
  }
  if (calls == 1 || e->fitness > best) {
    best = e->fitness;
#if BINARY
    for (int j = 0; j < DIM; ++j) point[j] = '0'+bit(e,j);
#else
    double *x = e->chromosome[0];
    snprintf(point, sizeof(point), "%.17g %.17g %.17g %.17g", x[0], x[1], x[2], x[3]);
#endif
    checkpoint();
  }
  for (int j = 0; j < 3; ++j)
    if (!hit[j] && best >= limit[j]) hit[j] = calls;
  if (calls % 1000 == 0) checkpoint();
  return TRUE;
}
