/* Adapted from GAUL-merge-study at e6358f3. */
/* All experimental code is confined to the comparison build. */
#include "study.h"
#include "gaul/ga_qsort.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef _MSC_VER
#define LOCAL __declspec(thread)
#else
#define LOCAL __thread
#endif
static LOCAL enum study_mode mode;
static LOCAL study_stats stats;
static LOCAL entity **cache;
static LOCAL size_t capacity;
static LOCAL int fail;
static void *allocate(size_t bytes)
{
  void *p = fail ? NULL : malloc(bytes);
  if (p) {
    ++stats.allocations;
    if (bytes > stats.peak)
      stats.peak = bytes;
  }
  return p;
}
#define sort_population library_sort_population
#define malloc allocate
#include "../../../src/ga_qsort.c"
#undef malloc
#undef sort_population

GAULFUNC void study_reset(enum study_mode next)
{
  free(cache);
  cache = NULL;
  capacity = 0;
  memset(&stats, 0, sizeof stats);
  mode = next;
  fail = 0;
}
GAULFUNC void study_finish(void)
{
  free(cache);
  cache = NULL;
  capacity = 0;
}
GAULFUNC void study_fail(void) { fail = 1; }
GAULFUNC void study_stats_read(study_stats *out) { *out = stats; }
static entity **workspace(size_t n, int reuse)
{
  entity **p;
  if (!reuse)
    return allocate(n * sizeof(*p));
  if (n <= capacity)
    return cache;
  free(cache);
  cache = NULL;
  capacity = 0;
  p = allocate(n * sizeof(*p));
  if (p) {
    capacity = n;
    cache = p;
  }
  return p;
}
static void flip(entity **a, size_t n)
{
  size_t i;
  for (i = 0; i < n / 2; i++) {
    entity *p = a[i];
    a[i] = a[n - 1 - i];
    a[n - 1 - i] = p;
  }
}
static int backwards(entity **a, size_t n)
{
  size_t i, j;
  int ties = 0;
  for (i = 1; i < n; i++) {
    if (a[i]->fitness < a[i - 1]->fitness)
      return 0;
    if (a[i]->fitness == a[i - 1]->fitness)
      ties = 1;
  }
  flip(a, n);
  if (ties)
    for (i = 0; i < n; i = j) {
      for (j = i + 1; j < n && a[j]->fitness == a[i]->fitness; j++) {
      }
      if (j - i > 1)
        flip(a + i, j - i);
    }
  ++stats.reversals;
  return 1;
}
static void insert_runs(entity **a, size_t n, size_t width)
{
  size_t i, k, j;
  for (i = 0; i < n; i += width)
    for (k = i + 1; k < n && k < i + width; k++) {
      entity *p = a[k];
      for (j = k; j > i && a[j - 1]->fitness < p->fitness; j--)
        a[j] = a[j - 1];
      a[j] = p;
    }
}
/* First try the common small nonnegative integer domain. */
static int count_small(entity **a, size_t n, int reuse)
{
  size_t pos[256] = {0}, i, j, offset = 0;
  entity **tmp;
  for (i = 0; i < n; i++) {
    double x = a[i]->fitness;
    if (x < 0 || x > 255 || (double)(unsigned)x != x)
      return 0;
    ++pos[(unsigned)x];
  }
  tmp = workspace(n, reuse);
  if (!tmp)
    return -1;
  for (i = 256; i-- > 0;) {
    j = pos[i];
    pos[i] = offset;
    offset += j;
  }
  for (i = 0; i < n; i++)
    tmp[pos[(unsigned)a[i]->fitness]++] = a[i];
  memcpy(a, tmp, n * sizeof(*a));
  if (!reuse)
    free(tmp);
  ++stats.counted;
  return 1;
}
/* Finite arbitrary scores, including negative values and signed zero. */
static unsigned slot(double x)
{
  uint64_t bits;
  if (x == 0)
    return 0;
  memcpy(&bits, &x, sizeof bits);
  return (unsigned)(((bits ^ (bits >> 32)) * UINT64_C(11400714819323198485)) >> 56);
}
static int buckets(entity **a, size_t n, int reuse)
{
  size_t pos[256] = {0}, used = 0, i, j, offset = 0;
  double key[256];
  unsigned order[96], k;
  entity **tmp;
  for (i = 0; i < n; i++) {
    double x = a[i]->fitness;
    k = slot(x);
    while (pos[k] && key[k] != x)
      k = (k + 1) & 255;
    if (!pos[k]) {
      if (used == 96)
        return 0;
      key[k] = x;
      order[used++] = k;
    }
    ++pos[k];
  }
  tmp = workspace(n, reuse);
  if (!tmp)
    return -1;
  for (i = 1; i < used; i++) {
    k = order[i];
    for (j = i; j && key[order[j - 1]] < key[k]; j--)
      order[j] = order[j - 1];
    order[j] = k;
  }
  for (i = 0; i < used; i++) {
    k = order[i];
    j = pos[k];
    pos[k] = offset + 1;
    offset += j;
  }
  for (i = 0; i < n; i++) {
    double x = a[i]->fitness;
    k = slot(x);
    while (!pos[k] || key[k] != x)
      k = (k + 1) & 255;
    tmp[pos[k]++ - 1] = a[i];
  }
  memcpy(a, tmp, n * sizeof(*a));
  if (!reuse)
    free(tmp);
  ++stats.hashed;
  return 1;
}
static int candidate(population *pop)
{
  entity **a = pop->entity_iarray, **tmp;
  size_t i, n, width, block = 1;
  int reuse = mode == REUSE || mode == ALL_OPT;
  if (pop->size < 2)
    return 1;
  if (pop->rank != ga_rank_fitness || pop->stable_size < (pop->size - 1) / 2)
    return 0;
  n = pop->size;
  if (n > SIZE_MAX / sizeof(*tmp))
    return 0;
  for (i = 0; i < n; i++)
    if (!isfinite(a[i]->fitness))
      return 0;
  for (i = 1; i < n; i++)
    if (a[i]->fitness > a[i - 1]->fitness)
      break;
  if (i == n)
    return 1;
  if ((mode == REVERSE_OPT || mode == ALL_OPT) && backwards(a, n))
    return 1;
  if ((mode == COUNT_OPT || mode == ALL_OPT) && n >= 128) {
    int c = count_small(a, n, reuse);
    if (!c && n >= 512)
      c = buckets(a, n, reuse);
    if (c)
      return c > 0;
  }
  if (mode == INSERT_OPT || mode == ALL_OPT)
    block = 16;
  if (mode >= BLOCK4 && mode <= BLOCK64)
    block = (size_t)4 << (mode - BLOCK4);
  if (n <= block) {
    insert_runs(a, n, block);
    return 1;
  }
  for (width = 1; width <= (n - 1) / 2; width *= 2) {
  }
  tmp = workspace(width, reuse);
  if (!tmp)
    return 0;
  if (block > 1)
    insert_runs(a, n, block);
  for (width = block; width < n; width *= 2)
    for (i = 0; i < n - width; i += 2 * width) {
      size_t end = i + 2 * width;
      merge_runs(pop, tmp, i, i + width, end < n ? end : n);
    }
  if (!reuse)
    free(tmp);
  return 1;
}
#ifdef K2_SURVIVAL
static LOCAL sort_hook hook;
GAULFUNC void study_hook(sort_hook next) { hook = next; }
#endif

void sort_population(population *pop)
{
#ifdef K2_SURVIVAL
  if (hook)
    hook(pop, 0);
#endif
  ++stats.sorts;
  if (!(mode == INTEGRATED ? merge_population(pop) : candidate(pop))) {
    ++stats.fallbacks;
    shuffle_population(pop);
  }
#ifdef K2_SURVIVAL
  if (hook)
    hook(pop, 1);
#endif
}
