/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef USE_OPENMP
#include <omp.h>
#endif

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "Tree chromosome line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

typedef struct {
  int live, fail_after, reject_encode, reject_chromosome;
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

static const ga_tree_node leaf[] = {{"X", -1, -1}};
static const ga_tree_node branch[] = {{"A", 2, 1}, {"C", -1, -1}, {"B", -1, -1}};
static const ga_tree_node unary[] = {{"D", -1, 1}, {"E", -1, -1}};

static const ga_tree_node *generate(int c, int nodes, int depth, int *n, void *data)
{
  state *s = data;
  CHECK(nodes >= 1 && depth >= 0);
  if (c == s->reject_chromosome) return NULL;
  *n = nodes >= 2 && depth ? 2 : 1;
  return *n == 2 ? unary : leaf;
}

static void check_tree(population *p, entity *item, int c, const char *word)
{
  int i, n;
  const ga_tree_node *nodes = ga_tree_nodes(p, item, c, &n);
  CHECK(nodes && n == (int)strlen(word));
  for (i = 0; i < n; ++i) CHECK(*(const char *)nodes[i].value == word[i]);
}

static void operators(ga_tree_config *cfg)
{
  state *s = cfg->values.userdata;
  population *p = ga_tree_population_new(4, 2, cfg), *other;
  entity *a = ga_get_free_entity(p), *b = ga_get_free_entity(p);
  entity *d = ga_get_free_entity(p), *t = ga_get_free_entity(p), *clone;
  ga_tree_node bad[] = {{"X", 1, 1}, {"Y", -1, -1}};
  ga_tree_node chain[] = {{"X", 1, -1}, {"Y", 2, -1}, {"Z", 3, -1}, {"W", -1, -1}};
  const ga_tree_node *view;
  int i, n, live;
  CHECK(!ga_tree_nodes(p, a, 0, &n) && !n);
  CHECK(!ga_tree_entity_write(p, a, "empty-tree.dat"));
  CHECK(!ga_tree_set(p, a, 0, leaf, 0) && !ga_tree_set(p, a, 2, leaf, 1));
  CHECK(!ga_tree_set(p, a, 0, bad, 2));
  bad[0].right = -1;
  bad[1].left = 0;
  CHECK(!ga_tree_set(p, a, 0, bad, 2));
  bad[1].left = -1;
  for (i = -2; i <= 2; ++i) {
    bad[0].left = i;
    if (i != 1) CHECK(!ga_tree_set(p, a, 0, bad, 2));
  }
  bad[0].left = 1;
  bad[1].value = NULL;
  CHECK(!ga_tree_set(p, a, 0, bad, 2));
  CHECK(!ga_tree_set(p, a, 0, chain, 4) && !ga_tree_set(p, a, 1, unary, 2));
  CHECK(!s->live && ga_seed_tree(p, a) && ga_entity_seed(p, b));
  CHECK(ga_tree_set(p, a, 0, branch, 3));
  a->fitness = 8;
  view = ga_tree_nodes(p, a, 0, &n);
  CHECK(n == 3 && view[0].left == 1 && view[0].right == 2);
  check_tree(p, a, 0, "ABC");
  s->reject_chromosome = 1;
  CHECK(!ga_seed_tree(p, a));
  s->reject_chromosome = -1;
  s->fail_after = 1;
  CHECK(!ga_tree_set(p, a, 0, unary, 2));
  s->fail_after = -1;
  CHECK(a->fitness == 8 && ga_tree_nodes(p, a, 0, NULL) == view);
  clone = ga_entity_clone(p, a);
  CHECK(clone->fitness == 8);
  for (i = 0; i < n; ++i)
    CHECK(view[i].value != ga_tree_nodes(p, clone, 0, NULL)[i].value);
  CHECK(ga_tree_crossover(p, a, b, d, t, 0, 1, 0));
  check_tree(p, d, 0, "ADEC");
  check_tree(p, t, 0, "B");
  CHECK(ga_tree_nodes(p, d, 0, NULL)[1].value != ga_tree_nodes(p, b, 0, NULL)[0].value);
  CHECK(ga_tree_nodes(p, t, 0, NULL)[0].value != view[1].value);
  CHECK(!ga_tree_crossover(p, a, b, d, d, 0, 0, 0));
  CHECK(!ga_tree_crossover(p, a, b, a, t, 0, 0, 0));
  CHECK(!ga_tree_crossover(p, a, b, d, t, 0, 3, 0));
  d->fitness = 7;
  live = s->live;
  s->fail_after = 2;
  CHECK(!ga_tree_crossover(p, a, b, d, t, 0, 0, 0));
  s->fail_after = -1;
  CHECK(d->fitness == 7 && s->live == live);
  CHECK(!ga_tree_crossover(p, d, b, a, t, 0, 2, 0)); /* five nodes */
  CHECK(!ga_tree_crossover(p, d, b, a, t, 0, 0, 1)); /* second child too large */
  CHECK(ga_tree_set(p, d, 0, unary, 2));
  CHECK(ga_tree_crossover(p, d, b, a, t, 0, 1, 0));
  CHECK(!ga_tree_crossover(p, a, b, d, t, 0, 2, 0)); /* depth three */
  check_tree(p, a, 0, "DDE");
  for (i = 0; i < 100; ++i) {
    ga_crossover_tree_subtrees(p, a, b, d, t);
    check_tree(p, t, 1, "X");
    ga_mutate_tree_subtree(p, a, d);
    CHECK(ga_tree_nodes(p, d, 0, &n) && n > 0 && n <= 4);
    check_tree(p, d, 1, "X");
  }
  other = ga_population_clone(p);
  CHECK(other && other->size == p->size && other->data == cfg);
  ga_extinction(p);
  check_tree(other, other->entity_iarray[0], 0, "DDE");
  ga_extinction(other);
  CHECK(!s->live);
}

static void persistence(ga_tree_config *cfg)
{
  state *s = cfg->values.userdata;
  population *p = ga_tree_population_new(2, 2, cfg), *q = ga_tree_population_new(2, 2, cfg);
  char path[] = "trees.dat";
  entity *a, *b;
  int live, i;
  FILE *fp;
  /* version, schema, second depth, node count, root cycle, duplicate link, payload length */
  const int offsets[] = {4, 12, 40, 52, 56, 60, 64};
  const int values[] = {2, 0, 1, 0, 0, 1, 0};
  CHECK(ga_tree_population_write(p, path) && ga_tree_population_read(q, path) && !q->size);
  a = ga_get_free_entity(p);
  CHECK(ga_seed_tree(p, a) && ga_tree_set(p, a, 0, branch, 3));
  a->fitness = -12.75;
  CHECK(ga_tree_entity_write(p, a, path));
  CHECK(!ga_population_write(p, path) && !ga_entity_write(p, a, path));
  CHECK(!ga_tree_population_read(q, path));
  s->reject_encode = 1;
  CHECK(!ga_tree_population_write(p, path));
  s->reject_encode = 0;
  b = ga_tree_entity_read(p, path);
  CHECK(b && b->fitness == a->fitness && ga_tree_set(p, b, 0, unary, 2));
  live = s->live;
  for (i = 0; i < (int)(sizeof offsets/sizeof offsets[0]); ++i) {
    CHECK(ga_tree_entity_write(p, a, path));
    fp = fopen(path, "r+b");
    CHECK(fp && !fseek(fp, offsets[i], SEEK_SET) && fputc(values[i], fp) != EOF && !fclose(fp));
    CHECK(!ga_tree_entity_read(p, path) && p->size == 2 && live == s->live);
  }
  CHECK(ga_tree_entity_write(p, a, path));
  {
    unsigned char bytes[256];
    size_t n, k;
    fp = fopen(path, "rb");
    CHECK(fp);
    n = fread(bytes, 1, sizeof bytes, fp);
    CHECK(!fclose(fp) && n == 112 && !memcmp(bytes, "TREE", 4));
    for (k = 0; k < n; ++k) {
      fp = fopen(path, "wb");
      CHECK(fp && fwrite(bytes, 1, k, fp) == k && !fclose(fp));
      CHECK(!ga_tree_entity_read(p, path) && p->size == 2 && live == s->live);
    }
  }
  CHECK(ga_tree_population_write(p, path));
  CHECK(!ga_tree_entity_read(q, path));
  s->fail_after = 9;
  CHECK(!ga_tree_population_read(q, path) && !q->size && live == s->live);
  s->fail_after = -1;
  fp = fopen(path, "ab");
  CHECK(fp && fputc(0, fp) != EOF && !fclose(fp));
  CHECK(!ga_tree_population_read(q, path) && !q->size && live == s->live);
  CHECK(ga_tree_population_write(p, path) && ga_tree_population_read(q, path));
  CHECK(q->size == 2 && !ga_tree_population_read(q, path));
  ga_extinction(p);
  check_tree(q, q->entity_iarray[0], 0, "ABC");
  check_tree(q, q->entity_iarray[1], 0, "DE");
  CHECK(ga_tree_nodes(q, q->entity_iarray[1], 0, NULL)[0].right == 1);
  ga_extinction(q);
  CHECK(!s->live && !remove(path));
}

static void deep_tree(ga_tree_config cfg)
{
  enum { N = 20000 };
  ga_tree_limit limit = {N, N-1};
  ga_tree_node *nodes = calloc(N, sizeof *nodes);
  population *p;
  entity *a;
  int i;
  cfg.limits = &limit;
  p = ga_tree_population_new(2, 1, &cfg);
  a = ga_get_free_entity(p);
  CHECK(nodes);
  for (i = 0; i < N; ++i) {
    nodes[i] = leaf[0];
    if (i+1 < N) nodes[i].left = i+1;
  }
  CHECK(ga_tree_set(p, a, 0, nodes, N));
  free(nodes);
  CHECK(ga_tree_nodes(p, ga_entity_clone(p, a), 0, &i) && i == N);
  ga_extinction(p);
}

int main(void)
{
  state s = {0, -1, 0, -1};
  ga_tree_limit limits[] = {{4, 2}, {1, 0}};
  ga_tree_config cfg = {{copy_value, release_value, encode, decode, &s, 89, 8}, limits, generate};
#ifdef USE_OPENMP
  omp_set_num_threads(1);
#endif
  random_seed(89);
  CHECK(!ga_tree_population_new(2, 1, NULL) && !ga_tree_population_new(2, 0, &cfg));
  operators(&cfg);
  persistence(&cfg);
  deep_tree(cfg);
  CHECK(!s.live);
  return 0;
}
