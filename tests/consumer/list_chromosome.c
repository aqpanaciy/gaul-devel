/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef USE_OPENMP
#include <omp.h>
#endif

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "List chromosome line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

typedef struct {
  int live, fail_after, reject_encode;
} state;

static void *copy_value(const void *src, void *data)
{
  state *s = data;
  char *result;
  if (!s->fail_after) return NULL;
  if (s->fail_after > 0) --s->fail_after;
  result = malloc(1);
  CHECK(result);
  *result = *(const char *)src;
  ++s->live;
  return result;
}

static void release_value(void *value, void *data)
{
  state *s = data;
  CHECK(value && s->live > 0);
  --s->live;
  free(value);
}

static uint32_t encode(const void *src, gaulbyte *dst, uint32_t capacity, void *data)
{
  state *s = data;
  if (!dst) return 1;
  if (capacity != 1 || s->reject_encode) return 0;
  *dst = *(const gaulbyte *)src;
  return 1;
}

static void *decode(const gaulbyte *src, uint32_t n, void *data)
{
  return n == 1 ? copy_value(src, data) : NULL;
}

static void check_word(entity *item, int c, const char *word)
{
  DLList *node = item->chromosome[c], *previous = NULL;
  while (node) {
    CHECK(*word && *(char *)node->data == *word && node->prev == previous);
    previous = node;
    node = node->next;
    ++word;
  }
  CHECK(!*word);
}

static void borrowed(void)
{
  char x = 'X', y = 'Y';
  population *p = ga_population_new(2, 1, 4);
  entity *a, *b;
  p->chromosome_constructor = ga_chromosome_list_allocate;
  p->chromosome_destructor = ga_chromosome_list_deallocate;
  p->chromosome_replicate = ga_chromosome_list_replicate;
  a = ga_get_free_entity(p);
  b = ga_get_free_entity(p);
  a->chromosome[0] = dlink_append(NULL, &x);
  b->chromosome[0] = dlink_append(NULL, &y);
  CHECK(!ga_list_insert(p, a, 0, 0, &y));
  p->chromosome_replicate(p, a, b, 0);
  p->chromosome_replicate(p, b, b, 0);
  CHECK(a->chromosome[0] != b->chromosome[0]);
  CHECK(dlink_data(b->chromosome[0]) == &x);
  ga_extinction(p);
}

static void operators(ga_list_config *cfg)
{
  state *s = cfg->userdata;
  population *p = ga_list_population_new(4, 2, 3, cfg), *other;
  entity *a = ga_get_free_entity(p), *b = ga_get_free_entity(p);
  entity *d = ga_get_free_entity(p), *t = ga_get_free_entity(p), *clone;
  int i;
  CHECK(!ga_list_remove(p, a, 0, 0) && !ga_list_swap(p, a, 0, 0, 0));
  CHECK(!ga_list_insert(p, a, 2, 0, "X") && !ga_list_insert(p, a, 0, -1, "X"));
  CHECK(!ga_list_insert(p, a, 0, 1, "X") && !ga_list_insert(p, a, 0, 0, NULL));
  CHECK(ga_list_crossover(p, a, b, d, t, 0, 0, 0));
  CHECK(ga_list_insert(p, a, 0, 0, "C") && ga_list_insert(p, a, 0, 0, "A"));
  CHECK(ga_list_insert(p, a, 0, 1, "B") && !ga_list_insert(p, a, 0, 3, "D"));
  CHECK(ga_list_insert(p, a, 1, 0, "Z"));
  CHECK(ga_list_insert(p, b, 0, 0, "X") && ga_list_insert(p, b, 0, 1, "Y"));
  check_word(a, 0, "ABC");
  a->fitness = 8;
  clone = ga_entity_clone(p, a);
  CHECK(clone->fitness == 8 && clone->chromosome[0] != a->chromosome[0]);
  CHECK(dlink_data(clone->chromosome[0]) != dlink_data(a->chromosome[0]));
  *(char *)dlink_data(clone->chromosome[0]) = 'D';
  CHECK(ga_list_swap(p, clone, 0, 0, 2) && clone->fitness == GA_MIN_FITNESS);
  check_word(clone, 0, "CBD");
  CHECK(ga_list_remove(p, clone, 0, 1) && ga_list_remove(p, clone, 0, 0));
  CHECK(ga_list_remove(p, clone, 0, 0));
  check_word(clone, 0, "");
  check_word(a, 0, "ABC");
  check_word(clone, 1, "Z");
  CHECK(ga_list_crossover(p, a, b, d, t, 0, 2, 1));
  check_word(d, 0, "ABY");
  check_word(t, 0, "XC");
  CHECK(!ga_list_crossover(p, a, b, d, t, 0, 3, 0));
  CHECK(!ga_list_crossover(p, a, b, a, t, 0, 0, 0));
  CHECK(!ga_list_crossover(p, a, b, d, d, 0, 0, 0));
  CHECK(!ga_list_crossover(p, a, b, d, t, 0, -1, 0));
  for (i = 0; i < 5; ++i) {
    int before = s->live;
    s->fail_after = i;
    CHECK(!ga_list_crossover(p, a, b, d, t, 0, 2, 1) && s->live == before);
    check_word(d, 0, "ABY");
    check_word(t, 0, "XC");
  }
  CHECK(!ga_list_insert(p, t, 0, 0, "P"));
  s->fail_after = -1;
  *(char *)dlink_data(d->chromosome[0]) = 'Q';
  check_word(a, 0, "ABC");
  for (i = 0; i < 200; ++i) {
    int nd, nt;
    p->crossover(p, a, b, d, t);
    nd = dlink_size(d->chromosome[0]);
    nt = dlink_size(t->chromosome[0]);
    CHECK(nd <= 3 && nt <= 3 && nd+nt == 5);
    CHECK(dlink_size(d->chromosome[1])+dlink_size(t->chromosome[1]) == 1);
    p->mutate(p, a, d);
    CHECK(dlink_size(d->chromosome[0]) == 3);
    check_word(d, 1, "Z");
  }
  check_word(a, 0, "ABC");
  check_word(b, 0, "XY");
  other = ga_population_clone(p);
  CHECK(other && other->size == p->size && other->data == cfg);
  ga_extinction(p);
  check_word(other->entity_iarray[0], 0, "ABC");
  ga_extinction(other);
  CHECK(!s->live);
}

static void file_bytes(char *path, const gaulbyte *bytes, size_t n)
{
  FILE *fp = fopen(path, "wb");
  CHECK(fp && fwrite(bytes, 1, n, fp) == n && !fclose(fp));
}

static void persistence(ga_list_config *cfg)
{
  state *s = cfg->userdata;
  char path[] = "list-roundtrip.dat";
  population *p = ga_list_population_new(2, 2, 4, cfg);
  population *q = ga_list_population_new(2, 2, 4, cfg);
  entity *a, *b, *copy;
  gaulbyte bytes[128];
  size_t n, i;
  FILE *fp;
  CHECK(ga_list_population_write(p, path) && ga_list_population_read(q, path) && !q->size);
  a = ga_get_free_entity(p);
  b = ga_get_free_entity(p);
  CHECK(ga_list_insert(p, a, 0, 0, "A") && ga_list_insert(p, b, 1, 0, "B"));
  a->fitness = -3.25;
  CHECK(ga_list_population_write(p, path));
  CHECK(!ga_population_write(p, path) && !ga_entity_write(p, a, path));
  CHECK(!ga_list_entity_read(q, path) && !ga_list_population_read(p, path));
  s->reject_encode = 1;
  CHECK(!ga_list_population_write(p, path));
  s->reject_encode = 0;
  ++cfg->schema;
  CHECK(!ga_list_population_read(q, path));
  --cfg->schema;
  s->fail_after = 1;
  CHECK(!ga_list_population_read(q, path) && !q->size && s->live == 2);
  s->fail_after = -1;
  fp = fopen(path, "rb");
  CHECK(fp);
  n = fread(bytes, 1, sizeof bytes, fp);
  CHECK(!fclose(fp) && n == 70 && !memcmp(bytes, "LIST", 4));
  for (i = 0; i < n; ++i) {
    file_bytes(path, bytes, i);
    CHECK(!ga_list_population_read(q, path) && !q->size && s->live == 2);
  }
  bytes[n] = 1;
  file_bytes(path, bytes, n+1);
  CHECK(!ga_list_population_read(q, path) && !q->size && s->live == 2);
  for (i = 0; i <= 40; i += 4) {
    if (i == 28 || i == 32) continue; /* fitness */
    bytes[i] ^= 0xff;
    file_bytes(path, bytes, n);
    CHECK(!ga_list_population_read(q, path) && !q->size && s->live == 2);
    bytes[i] ^= 0xff;
  }
  file_bytes(path, bytes, n);
  CHECK(ga_list_population_read(q, path) && q->size == 2);
  CHECK(q->entity_iarray[0]->fitness == -3.25);
  check_word(q->entity_iarray[0], 0, "A");
  check_word(q->entity_iarray[0], 1, "");
  check_word(q->entity_iarray[1], 1, "B");
  CHECK(ga_list_entity_write(p, a, path));
  copy = ga_list_entity_read(q, path);
  CHECK(copy && q->size == 3 && copy->fitness == -3.25);
  CHECK(dlink_data(copy->chromosome[0]) != dlink_data(a->chromosome[0]));
  CHECK(!remove(path));
  ga_extinction(q);
  ga_extinction(p);
  CHECK(!s->live);
}

static void long_list(ga_list_config *cfg)
{
  enum { N = 4096 };
  population *p = ga_list_population_new(2, 1, N, cfg);
  entity *a = ga_get_free_entity(p), *b;
  int i;
  for (i = 0; i < N; ++i) CHECK(ga_list_insert(p, a, 0, i, "L"));
  b = ga_entity_clone(p, a);
  CHECK(ga_list_remove(p, a, 0, N-1));
  CHECK(dlink_size(a->chromosome[0]) == N-1 && dlink_size(b->chromosome[0]) == N);
  ga_extinction(p);
}

int main(void)
{
  state s = {0, -1, 0};
  ga_list_config cfg = {copy_value, release_value, encode, decode, &s, 88, 8};
  population *zero;
#ifdef USE_OPENMP
  omp_set_num_threads(1);
#endif
  random_seed(88);
  CHECK(!ga_list_population_new(1, 1, 2, NULL));
  CHECK(!ga_list_population_new(1, 0, 2, &cfg));
  zero = ga_list_population_new(1, 1, 0, &cfg);
  CHECK(!ga_list_insert(zero, ga_get_free_entity(zero), 0, 0, "X"));
  ga_extinction(zero);
  borrowed();
  operators(&cfg);
  persistence(&cfg);
  long_list(&cfg);
  CHECK(!s.live);
  return 0;
}
