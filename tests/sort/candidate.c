/* Independent sorting experiment. Compiled only by tests/sort/CMakeLists.txt. */
#include "study.h"
#include "gaul/ga_qsort.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>

typedef struct {
  entity *item;
  population *owner;
  int index;
} entry;

/* Controls and measurements are per test thread. The comparator needs
 * neither the controls nor any static pointer to the current population. */
#ifdef _MSC_VER
#define LOCAL __declspec(thread)
#else
#define LOCAL __thread
#endif
static LOCAL enum study_mode mode = AUTO_MODE;
static LOCAL study_stats stats;
static LOCAL size_t live_bytes;

/* Compile the production sort here only in the standalone study. Keep
 * both private paths accessible without exporting testing hooks in GAUL. */
static void *study_buffer(size_t bytes)
{
  void *buffer = mode == FAIL_INTEGRATED ? NULL : malloc(bytes);
  if (buffer) {
    ++stats.allocations;
    live_bytes += bytes;
    if (live_bytes > stats.peak) stats.peak = live_bytes;
  }
  return buffer;
}

#define sort_population library_sort_population
#define malloc study_buffer
#include "../../src/ga_qsort.c"
#undef malloc
#undef sort_population

GAULFUNC void study_reset(enum study_mode next)
{
  study_stats zero = {0};
  stats = zero;
  mode = next;
}

GAULFUNC void study_stats_read(study_stats *out)
{
  *out = stats;
}

static int rank_sign(population *pop, entity *a, entity *b)
{
  if (pop->rank == ga_rank_fitness)
    return (a->fitness > b->fitness) - (a->fitness < b->fitness);
  return pop->rank(pop, a, pop, b);
}

#include "merge.h"
#include "intro.h"

static int compare_entries(const void *left, const void *right)
{
  const entry *a = left, *b = right;
  int sign = rank_sign(a->owner, a->item, b->item);
  if (sign) return sign > 0 ? -1 : 1; /* GArank can return INT_MIN. */
  return (a->index > b->index) - (a->index < b->index);
}

void sort_population(population *pop)
{
  int i, ordered = 1, n = pop->size;
  void *buffer;
  size_t bytes;
  enum study_mode algorithm;
  if (mode == AUTO_MODE) {
    const char *name = getenv("GAUL_SORT_STUDY");
    if (!name || !strcmp(name, "qsort")) mode = GUARDED;
    else if (!strcmp(name, "merge")) mode = MERGE;
    else if (!strcmp(name, "tim")) mode = TIM;
    else if (!strcmp(name, "intro")) mode = INTRO;
    else abort();
  }
  algorithm = mode == FAIL_TIM ? TIM : mode == FAIL_MERGE ? MERGE :
              mode == FORCE_HEAP || mode == FAIL_INTRO ? INTRO : mode;
  bytes = algorithm == INTRO ? sizeof(int) :
          algorithm == TIM || algorithm == MERGE ? sizeof(entity *) : sizeof(entry);
  ++stats.sorts;
  if (mode == SHUFFLE) {
    shuffle_population(pop);
    return;
  }
  if (mode == INTEGRATED || mode == FAIL_INTEGRATED) {
    size_t saved = live_bytes;
    int sorted = merge_population(pop);
    live_bytes = saved;
    if (!sorted) goto fallback;
    return;
  }
  if (n < 2) return;

  /* One initial pass fixes the first entry. Each further round closes
   * the remaining interval by two. An earlier cutoff can expose a
   * partially ordered tail, even when every survivor is correct. */
  if ((mode != FORCE_FULL && pop->stable_size < (n - 1) / 2) ||
      (size_t)n > SIZE_MAX / bytes)
    goto fallback;
  for (i = 0; i < n; ++i)
    if (!isfinite(pop->entity_iarray[i]->fitness)) goto fallback;
  for (i = 1; i < n; ++i)
    if (rank_sign(pop, pop->entity_iarray[i], pop->entity_iarray[i-1]) > 0) {
      ordered = 0;
      break;
    }
  if (ordered) return;

  if (algorithm == TIM && n < 64) {
    natural_run(pop, 0, n, n);
    return;
  }
  bytes *= (size_t)n;
  buffer = mode >= FAIL_ALLOC ? NULL : malloc(bytes);
  if (!buffer) goto fallback;
  ++stats.allocations;
  live_bytes += bytes;
  if (live_bytes > stats.peak) stats.peak = live_bytes;
  if (algorithm == MERGE) merge_sort(pop, buffer, n);
  else if (algorithm == INTRO) intro_sort(pop, buffer, n, mode == FORCE_HEAP);
  else if (algorithm == TIM) tim_sort(pop, buffer, n);
  else {
    entry *items = buffer;
    for (i = 0; i < n; ++i) {
      items[i].item = pop->entity_iarray[i];
      items[i].owner = pop;
      items[i].index = i;
    }
    qsort(items, (size_t)n, sizeof(entry), compare_entries);
    for (i = 0; i < n; ++i) pop->entity_iarray[i] = items[i].item;
  }
  free(buffer);
  live_bytes -= bytes;
  return;

fallback:
  ++stats.fallbacks;
  shuffle_population(pop);
}
