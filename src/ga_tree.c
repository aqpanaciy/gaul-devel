/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Ordered binary trees. Canonical preorder keeps each subtree contiguous. */
#include "gaul.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  int count;
  ga_tree_node *nodes;
} tree;

typedef struct {
  int index, depth;
  int *link;
} visit;

static void discard(const ga_tree_config *cfg, tree *t)
{
  if (!t) return;
  while (t->count)
    cfg->values.release((void *)t->nodes[--t->count].value, cfg->values.userdata);
  free(t->nodes);
  free(t);
}

static void destroy_trees(population *pop, entity *item)
{
  int c;
  for (c = 0; c < pop->num_chromosomes; ++c)
    discard(pop->data, item->chromosome[c]);
  s_free(item->chromosome);
  item->chromosome = NULL;
}

static const ga_tree_config *configuration(const population *pop)
{
  return pop && pop->chromosome_destructor == destroy_trees ? pop->data : NULL;
}

static int valid(const population *pop, const entity *item, int c)
{
  return configuration(pop) && item && item->chromosome && c >= 0 && c < pop->num_chromosomes;
}

/* Validate all edges before copying any application values. A visit can
 * add at most one net stack entry per previously unseen vertex. */
static tree *build(const ga_tree_config *cfg, ga_tree_limit limit, const ga_tree_node *src, int n)
{
  tree *t;
  visit *stack;
  unsigned char *seen;
  int pending = 1, used = 0, root;
  if (!src || n < 1 || n > limit.max_nodes) return NULL;
  t = calloc(1, sizeof *t);
  if (!t) return NULL;
  t->nodes = calloc(n, sizeof *t->nodes);
  stack = calloc((size_t)n+1, sizeof *stack);
  seen = calloc(n, 1);
  if (!t->nodes || !stack || !seen) goto fail;
  stack[0].index = 0;
  stack[0].link = &root;
  while (pending) {
    visit v = stack[--pending];
    ga_tree_node *out;
    const ga_tree_node *in;
    if (v.index < 0 || v.index >= n || seen[v.index] || v.depth > limit.max_depth) goto fail;
    seen[v.index] = 1;
    in = &src[v.index];
    if (!in->value) goto fail;
    *v.link = used;
    out = &t->nodes[used++];
    out->value = in->value;
    out->left = out->right = -1;
    if (in->right != -1) {
      stack[pending].index = in->right;
      stack[pending].depth = v.depth+1;
      stack[pending++].link = &out->right;
    }
    if (in->left != -1) {
      stack[pending].index = in->left;
      stack[pending].depth = v.depth+1;
      stack[pending++].link = &out->left;
    }
  }
  if (used != n) goto fail;
  while (t->count < n) {
    ga_tree_node *node = &t->nodes[t->count];
    node->value = cfg->values.copy(node->value, cfg->values.userdata);
    if (!node->value) goto fail;
    ++t->count;
  }
  free(stack);
  free(seen);
  return t;
fail:
  free(stack);
  free(seen);
  discard(cfg, t);
  return NULL;
}

static void install(const ga_tree_config *cfg, entity *item, int c, tree *t)
{
  discard(cfg, item->chromosome[c]);
  item->chromosome[c] = t;
}

static void replicate_tree(const population *pop, entity *parent, entity *child, int c)
{
  const ga_tree_config *cfg = configuration(pop);
  tree *t, *copy = NULL;
  if (parent == child) return;
  if (!valid(pop, parent, c) || !valid(pop, child, c)) die("Invalid tree copy.");
  t = parent->chromosome[c];
  if (t && !(copy = build(cfg, cfg->limits[c], t->nodes, t->count)))
    die("Unable to copy tree chromosome.");
  install(cfg, child, c, copy);
}

/* The population fill loop ignores the seed callback's return value.
 * Never pass a partially initialized individual on to evaluation. */
static boolean seed_required(population *pop, entity *item)
{
  if (!ga_seed_tree(pop, item)) die("Unable to initialize tree chromosomes.");
  return TRUE;
}

GAULFUNC population *ga_tree_population_new(int size, int chromosomes, ga_tree_config *config)
{
  population *pop;
  int c, largest = 0;
  if (!config || !config->values.copy || !config->values.release || !config->limits ||
      size < 0 || size >= INT_MAX/4 || (size_t)(size+1) > SIZE_MAX/4/sizeof(entity *) ||
      chromosomes <= 0 || (size_t)chromosomes > SIZE_MAX/sizeof(void *)) return NULL;
  for (c = 0; c < chromosomes; ++c) {
    int n = config->limits[c].max_nodes;
    if (n < 1 || config->limits[c].max_depth < 0 ||
        (size_t)n > SIZE_MAX/sizeof(ga_tree_node) || (size_t)n+1 > SIZE_MAX/sizeof(visit))
      return NULL;
    if (n > largest) largest = n;
  }
  ga_init_openmp();
  pop = ga_population_new(size, chromosomes, largest);
  pop->data = config;
  /* Only the zero-filled pointer slots are shared with list allocation. */
  pop->chromosome_constructor = ga_chromosome_list_allocate;
  pop->chromosome_destructor = destroy_trees;
  pop->chromosome_replicate = replicate_tree;
  pop->seed = config->generate ? seed_required : NULL;
  pop->mutate = ga_mutate_tree_subtree;
  pop->crossover = ga_crossover_tree_subtrees;
  return pop;
}

GAULFUNC int ga_tree_set(population *pop, entity *item, int c, const ga_tree_node *nodes, int count)
{
  const ga_tree_config *cfg = configuration(pop);
  tree *t;
  if (!valid(pop, item, c)) return 0;
  t = build(cfg, cfg->limits[c], nodes, count);
  if (!t) return 0;
  install(cfg, item, c, t);
  ga_entity_blank(pop, item);
  return 1;
}

GAULFUNC const ga_tree_node *ga_tree_nodes(const population *pop, const entity *item, int c, int *count)
{
  const tree *t;
  if (count) *count = 0;
  if (!valid(pop, item, c) || !(t = item->chromosome[c])) return NULL;
  if (count) *count = t->count;
  return t->nodes;
}

static tree *generate(const ga_tree_config *cfg, int c, ga_tree_limit limit)
{
  int n = 0;
  const ga_tree_node *src;
  if (!cfg->generate) return NULL;
  src = cfg->generate(c, limit.max_nodes, limit.max_depth, &n, cfg->values.userdata);
  return build(cfg, limit, src, n);
}

GAULFUNC boolean ga_seed_tree(population *pop, entity *item)
{
  const ga_tree_config *cfg = configuration(pop);
  int c;
  tree **staged;
  if (!valid(pop, item, 0)) return FALSE;
  staged = calloc(pop->num_chromosomes, sizeof *staged);
  if (!staged) return FALSE;
  for (c = 0; c < pop->num_chromosomes; ++c) {
    staged[c] = generate(cfg, c, cfg->limits[c]);
    if (!staged[c]) {
      while (c) discard(cfg, staged[--c]);
      free(staged);
      return FALSE;
    }
  }
  for (c = 0; c < pop->num_chromosomes; ++c) install(cfg, item, c, staged[c]);
  free(staged);
  ga_entity_blank(pop, item);
  return TRUE;
}

static int subtree_size(const tree *t, int at)
{
  int end = at, slots = 1;
  while (slots) {
    const ga_tree_node *node = &t->nodes[end++];
    slots += (node->left >= 0) + (node->right >= 0) - 1;
  }
  return end-at;
}

static int depth(const tree *t, int at)
{
  int i = 0, d = 0;
  while (i != at) {
    int right = t->nodes[i].right;
    i = right >= 0 && right <= at ? right : t->nodes[i].left;
    ++d;
  }
  return d;
}

/* Splice two known preorder ranges, rebuilding links from child presence
 * in reverse order. build checks the depth of the combined tree. */
static tree *graft(const ga_tree_config *cfg, int c, const tree *a, int i, const tree *b, int j)
{
  int removed = subtree_size(a, i), added = subtree_size(b, j);
  int rest = a->count-removed, n, k, top = 0;
  int *roots;
  ga_tree_node *nodes;
  tree *result = NULL;
  if (added > cfg->limits[c].max_nodes-rest) return NULL;
  n = rest+added;
  nodes = calloc(n, sizeof *nodes);
  roots = calloc(n, sizeof *roots);
  if (nodes && roots) {
    memcpy(nodes, a->nodes, i*sizeof *nodes);
    memcpy(nodes+i, b->nodes+j, added*sizeof *nodes);
    memcpy(nodes+i+added, a->nodes+i+removed, (rest-i)*sizeof *nodes);
    for (k = n-1; k >= 0; --k) {
      if (nodes[k].left >= 0) nodes[k].left = roots[--top];
      if (nodes[k].right >= 0) nodes[k].right = roots[--top];
      roots[top++] = k;
    }
    result = build(cfg, cfg->limits[c], nodes, n);
  }
  free(roots);
  free(nodes);
  return result;
}

GAULFUNC void ga_mutate_tree_subtree(population *pop, entity *parent, entity *child)
{
  const ga_tree_config *cfg = configuration(pop);
  int c, i, k;
  tree *t, *branch, *result;
  ga_tree_limit limit;
  if (!valid(pop, parent, 0) || !valid(pop, child, 0) || parent == child)
    die("Invalid tree mutation.");
  c = random_int(pop->num_chromosomes);
  t = parent->chromosome[c];
  if (!t) die("Uninitialized tree.");
  i = random_int(t->count);
  limit = cfg->limits[c];
  limit.max_nodes -= t->count-subtree_size(t, i);
  limit.max_depth -= depth(t, i);
  branch = generate(cfg, c, limit);
  result = branch ? graft(cfg, c, t, i, branch, 0) : NULL;
  discard(cfg, branch);
  for (k = 0; k < pop->num_chromosomes; ++k) {
    if (k == c && result) install(cfg, child, k, result);
    else replicate_tree(pop, parent, child, k);
  }
  ga_entity_blank(pop, child);
}

GAULFUNC int ga_tree_crossover(population *pop, entity *mother, entity *father, entity *daughter,
                               entity *son, int c, int m, int f)
{
  const ga_tree_config *cfg = configuration(pop);
  tree *a, *b, *d, *s;
  if (!valid(pop, mother, c) || !valid(pop, father, c) || !valid(pop, daughter, c) ||
      !valid(pop, son, c) || daughter == son || mother == daughter || mother == son ||
      father == daughter || father == son) return 0;
  a = mother->chromosome[c];
  b = father->chromosome[c];
  if (!a || !b || m < 0 || m >= a->count || f < 0 || f >= b->count) return 0;
  d = graft(cfg, c, a, m, b, f);
  if (!d) return 0;
  s = graft(cfg, c, b, f, a, m);
  if (!s) {
    discard(cfg, d);
    return 0;
  }
  install(cfg, daughter, c, d);
  install(cfg, son, c, s);
  ga_entity_blank(pop, daughter);
  ga_entity_blank(pop, son);
  return 1;
}

GAULFUNC void ga_crossover_tree_subtrees(population *pop, entity *mother, entity *father,
                                        entity *daughter, entity *son)
{
  int c;
  if (!valid(pop, mother, 0) || !valid(pop, father, 0) || !valid(pop, daughter, 0) ||
      !valid(pop, son, 0) || daughter == son || mother == daughter || mother == son ||
      father == daughter || father == son) die("Invalid tree crossover.");
  for (c = 0; c < pop->num_chromosomes; ++c) {
    tree *a = mother->chromosome[c], *b = father->chromosome[c];
    int m, f;
    if (!a || !b) die("Uninitialized tree.");
    m = random_int(a->count);
    f = random_int(b->count);
    if (!ga_tree_crossover(pop, mother, father, daughter, son, c, m, f)) {
      replicate_tree(pop, mother, daughter, c);
      replicate_tree(pop, father, son, c);
    }
  }
  ga_entity_blank(pop, daughter);
  ga_entity_blank(pop, son);
}

static const ga_list_config *value_config(const population *pop)
{
  const ga_tree_config *cfg = configuration(pop);
  return cfg ? &cfg->values : NULL;
}

#define RECORD_MAGIC 0x45455254
#include "ga_records.h"

static int write_limits(const population *pop, record_buffer *b)
{
  const ga_tree_config *cfg = pop->data;
  int c;
  for (c = 0; c < pop->num_chromosomes; ++c)
    if (!put_word(b, cfg->limits[c].max_nodes) || !put_word(b, cfg->limits[c].max_depth)) return 0;
  return 1;
}

static int read_limits(const population *pop, record_buffer *b)
{
  const ga_tree_config *cfg = pop->data;
  uint32_t word;
  int c;
  for (c = 0; c < pop->num_chromosomes; ++c)
    if (!get_word(b, &word) || word != (uint32_t)cfg->limits[c].max_nodes ||
        !get_word(b, &word) || word != (uint32_t)cfg->limits[c].max_depth) return 0;
  return 1;
}

static int encode_item(const population *pop, const entity *item, record_buffer *b)
{
  const ga_list_config *cfg = value_config(pop);
  uint64_t bits;
  int c, i;
  memcpy(&bits, &item->fitness, sizeof bits);
  if (!put_word(b, (uint32_t)bits) || !put_word(b, (uint32_t)(bits >> 32))) return 0;
  for (c = 0; c < pop->num_chromosomes; ++c) {
    const tree *t = item->chromosome[c];
    if (!t || !put_word(b, t->count)) return 0;
    for (i = 0; i < t->count; ++i) {
      const ga_tree_node *node = &t->nodes[i];
      uint32_t n = cfg->encode(node->value, NULL, 0, cfg->userdata);
      gaulbyte *p;
      if (!n || n > cfg->max_bytes || !put_word(b, (uint32_t)node->left) ||
          !put_word(b, (uint32_t)node->right) || !put_word(b, n)) return 0;
      p = reserve_bytes(b, n);
      if (!p || cfg->encode(node->value, p, n, cfg->userdata) != n) return 0;
    }
  }
  return 1;
}

static int decode_tree(population *pop, entity *item, int c, record_buffer *b)
{
  const ga_tree_config *cfg = pop->data;
  const ga_list_config *values = &cfg->values;
  uint32_t count, i, left, right, n;
  ga_tree_node *nodes;
  tree *result = NULL;
  if (!get_word(b, &count) || !count || count > (uint32_t)cfg->limits[c].max_nodes ||
      count > (b->capacity-b->used)/13) return 0;
  nodes = calloc(count, sizeof *nodes);
  if (!nodes) return 0;
  for (i = 0; i < count; ++i) {
    if (!get_word(b, &left) || (left != UINT32_MAX && left >= count) ||
        !get_word(b, &right) || (right != UINT32_MAX && right >= count) ||
        !get_word(b, &n) || !n || n > values->max_bytes || n > b->capacity-b->used) break;
    nodes[i].left = left == UINT32_MAX ? -1 : (int)left;
    nodes[i].right = right == UINT32_MAX ? -1 : (int)right;
    nodes[i].value = values->decode(b->bytes+b->used, n, values->userdata);
    if (!nodes[i].value) break;
    b->used += n;
  }
  if (i == count) result = build(cfg, cfg->limits[c], nodes, (int)count);
  while (i) values->release((void *)nodes[--i].value, values->userdata);
  free(nodes);
  if (!result) return 0;
  install(cfg, item, c, result);
  return 1;
}

static int decode_item(population *pop, entity *item, record_buffer *b)
{
  uint32_t lo, hi;
  uint64_t bits;
  int c;
  if (!get_word(b, &lo) || !get_word(b, &hi)) return 0;
  bits = lo | ((uint64_t)hi << 32);
  memcpy(&item->fitness, &bits, sizeof bits);
  for (c = 0; c < pop->num_chromosomes; ++c)
    if (!decode_tree(pop, item, c, b)) return 0;
  return 1;
}

GAULFUNC int ga_tree_entity_write(const population *pop, const entity *item, const char *path)
{
  return valid(pop, item, 0) && write_records(pop, item, path);
}

GAULFUNC entity *ga_tree_entity_read(population *pop, const char *path)
{
  return read_records(pop, path, 1) ? pop->entity_iarray[pop->size-1] : NULL;
}

GAULFUNC int ga_tree_population_write(const population *pop, const char *path)
{
  return write_records(pop, NULL, path);
}

GAULFUNC int ga_tree_population_read(population *pop, const char *path)
{
  return read_records(pop, path, 0);
}
