/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Variable-length chromosomes with application-defined, owned alleles. */
#include "gaul.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void release_nodes(const ga_list_config *cfg, DLList *head)
{
  DLList *node;
  for (node = head; node; node = node->next)
    cfg->release(node->data, cfg->userdata);
  dlink_free_all(head);
}

static void destroy_lists(population *pop, entity *item)
{
  int c;
  for (c = 0; c < pop->num_chromosomes; ++c) {
    release_nodes(pop->data, item->chromosome[c]);
    item->chromosome[c] = NULL;
  }
  ga_chromosome_list_deallocate(pop, item);
}

static const ga_list_config *configuration(const population *pop)
{
  if (!pop || pop->chromosome_destructor != destroy_lists) return NULL;
  return pop->data;
}

static int valid(const population *pop, const entity *item, int c)
{
  return configuration(pop) && item && item->chromosome && c >= 0 && c < pop->num_chromosomes;
}

/* Return the head after linking an owned value before right. */
static DLList *link_value(DLList *head, DLList *left, DLList *right, void *value)
{
  DLList *node = dlink_new();
  node->data = value;
  node->prev = left;
  node->next = right;
  if (right) right->prev = node;
  if (left) left->next = node;
  return left ? head : node;
}

/* Build from the tail so copying and recombination stay linear. */
static int copy_join(const ga_list_config *cfg, DLList *prefix, int count,
                     DLList *suffix, DLList **out)
{
  DLList *head = NULL, *tail = NULL;
  while (count || suffix) {
    DLList *source = count ? prefix : suffix;
    void *value = cfg->copy(source->data, cfg->userdata);
    if (!value) {
      release_nodes(cfg, head);
      return 0;
    }
    head = link_value(head, tail, NULL, value);
    tail = tail ? tail->next : head;
    if (count) {
      prefix = source->next;
      --count;
    } else suffix = source->next;
  }
  *out = head;
  return 1;
}

static void replicate_list(const population *pop, entity *parent, entity *child, int c)
{
  DLList *copy;
  if (parent == child) return;
  if (!valid(pop, parent, c) || !valid(pop, child, c) ||
      !copy_join(pop->data, NULL, 0, parent->chromosome[c], &copy))
    die("Unable to copy list chromosome.");
  release_nodes(pop->data, child->chromosome[c]);
  child->chromosome[c] = copy;
}

GAULFUNC population *ga_list_population_new(int size, int chromosomes, int limit, ga_list_config *config)
{
  population *pop;
  if (!config || !config->copy || !config->release || size < 0 ||
      size >= INT_MAX/4 || (size_t)(size+1) > SIZE_MAX/4/sizeof(entity *) ||
      chromosomes <= 0 || (size_t)chromosomes > SIZE_MAX/sizeof(void *) || limit < 0)
    return NULL;
  ga_init_openmp();
  pop = ga_population_new(size, chromosomes, limit);
  pop->data = config;
  pop->chromosome_constructor = ga_chromosome_list_allocate;
  pop->chromosome_destructor = destroy_lists;
  pop->chromosome_replicate = replicate_list;
  pop->chromosome_to_string = ga_chromosome_list_to_string;
  pop->mutate = ga_mutate_list_swap;
  pop->crossover = ga_crossover_list_singlepoints;
  return pop;
}

GAULFUNC int ga_list_insert(population *pop, entity *item, int c, int index, const void *value)
{
  const ga_list_config *cfg = configuration(pop);
  DLList *head, *right, *left;
  void *copy;
  int length;
  if (!valid(pop, item, c) || !value || index < 0) return 0;
  head = item->chromosome[c];
  length = dlink_size(head);
  if (length >= pop->len_chromosomes || index > length) return 0;
  copy = cfg->copy(value, cfg->userdata);
  if (!copy) return 0;
  right = dlink_nth(head, index);
  left = right ? right->prev : dlink_last(head);
  item->chromosome[c] = link_value(head, left, right, copy);
  ga_entity_blank(pop, item);
  return 1;
}

GAULFUNC int ga_list_remove(population *pop, entity *item, int c, int index)
{
  const ga_list_config *cfg = configuration(pop);
  DLList *node;
  if (!valid(pop, item, c) || index < 0) return 0;
  node = dlink_nth(item->chromosome[c], index);
  if (!node) return 0;
  item->chromosome[c] = dlink_delete_link(item->chromosome[c], node);
  cfg->release(node->data, cfg->userdata);
  dlink_free(node);
  ga_entity_blank(pop, item);
  return 1;
}

GAULFUNC int ga_list_swap(population *pop, entity *item, int c, int first, int second)
{
  DLList *a, *b;
  void *tmp;
  if (!valid(pop, item, c) || first < 0 || second < 0) return 0;
  a = dlink_nth(item->chromosome[c], first);
  b = dlink_nth(item->chromosome[c], second);
  if (!a || !b) return 0;
  if (a == b) return 1;
  tmp = a->data;
  a->data = b->data;
  b->data = tmp;
  ga_entity_blank(pop, item);
  return 1;
}

GAULFUNC int ga_list_crossover(population *pop, entity *mother, entity *father, entity *daughter,
                               entity *son, int c, int m, int f)
{
  DLList *a, *b, *d, *s;
  int na, nb;
  if (!valid(pop, mother, c) || !valid(pop, father, c) || !valid(pop, daughter, c) ||
      !valid(pop, son, c) || daughter == son || mother == daughter || mother == son ||
      father == daughter || father == son || m < 0 || f < 0) return 0;
  a = mother->chromosome[c];
  b = father->chromosome[c];
  na = dlink_size(a);
  nb = dlink_size(b);
  if (m > na || f > nb || nb-f > pop->len_chromosomes-m ||
      na-m > pop->len_chromosomes-f) return 0;
  if (!copy_join(pop->data, a, m, dlink_nth(b, f), &d)) return 0;
  if (!copy_join(pop->data, b, f, dlink_nth(a, m), &s)) {
    release_nodes(pop->data, d);
    return 0;
  }
  release_nodes(pop->data, daughter->chromosome[c]);
  release_nodes(pop->data, son->chromosome[c]);
  daughter->chromosome[c] = d;
  son->chromosome[c] = s;
  ga_entity_blank(pop, daughter);
  ga_entity_blank(pop, son);
  return 1;
}

GAULFUNC void ga_mutate_list_swap(population *pop, entity *parent, entity *child)
{
  int c, n, first, second;
  if (!valid(pop, parent, 0) || !valid(pop, child, 0) || child == parent)
    die("Invalid list mutation.");
  ga_entity_blank(pop, child);
  for (c = 0; c < pop->num_chromosomes; ++c)
    replicate_list(pop, parent, child, c);
  c = random_int(pop->num_chromosomes);
  n = dlink_size(child->chromosome[c]);
  if (n < 2) return;
  first = random_int(n);
  second = random_int(n-1);
  ga_list_swap(pop, child, c, first, second + (second >= first));
}

GAULFUNC void ga_crossover_list_singlepoints(population *pop, entity *mother, entity *father,
                                             entity *daughter, entity *son)
{
  int c;
  if (!valid(pop, mother, 0) || !valid(pop, father, 0)) die("Invalid list parents.");
  for (c = 0; c < pop->num_chromosomes; ++c) {
    int a = dlink_size(mother->chromosome[c]), b = dlink_size(father->chromosome[c]);
    int m = random_int((unsigned)a+1);
    /* Choose a second cut in the interval satisfying both length limits. */
    int low = m > pop->len_chromosomes-b ? m-(pop->len_chromosomes-b) : 0;
    int high = pop->len_chromosomes-(a-m);
    int f;
    if (high > b) high = b;
    f = low + (int)random_int((unsigned)(high-low)+1);
    if (!ga_list_crossover(pop, mother, father, daughter, son, c, m, f))
      die("Unable to cross list chromosomes.");
  }
}

/* LIST 1 stores values, never process pointers or callback addresses.
 * Stage encoding before opening the destination. All words are little endian. */
typedef struct {
  gaulbyte *bytes;
  size_t used, capacity;
} list_buffer;

static gaulbyte *reserve_bytes(list_buffer *b, size_t n)
{
  size_t need;
  gaulbyte *p;
  if (n > LONG_MAX - b->used) return NULL;
  need = b->used + n;
  if (need > b->capacity) {
    size_t cap = need > LONG_MAX/2 ? need : need*2;
    p = realloc(b->bytes, cap);
    if (!p) return NULL;
    b->bytes = p;
    b->capacity = cap;
  }
  p = b->bytes + b->used;
  b->used = need;
  return p;
}

static int put_word(list_buffer *b, uint32_t value)
{
  int i;
  gaulbyte *p = reserve_bytes(b, 4);
  if (!p) return 0;
  for (i = 0; i < 4; ++i) p[i] = (gaulbyte)(value >> (8*i));
  return 1;
}

static int get_word(list_buffer *b, uint32_t *value)
{
  int i;
  if (b->capacity-b->used < 4) return 0;
  *value = 0;
  for (i = 0; i < 4; ++i) *value |= (uint32_t)b->bytes[b->used++] << (8*i);
  return 1;
}

static int encode_item(const population *pop, const entity *item, list_buffer *b)
{
  const ga_list_config *cfg = pop->data;
  uint64_t bits;
  int c;
  memcpy(&bits, &item->fitness, sizeof bits);
  if (!put_word(b, (uint32_t)bits) || !put_word(b, (uint32_t)(bits >> 32))) return 0;
  for (c = 0; c < pop->num_chromosomes; ++c) {
    DLList *node = item->chromosome[c];
    int count = dlink_size(node);
    if (count > pop->len_chromosomes || !put_word(b, count)) return 0;
    for (; node; node = node->next) {
      uint32_t n = cfg->encode(node->data, NULL, 0, cfg->userdata);
      gaulbyte *p;
      if (!n || n > cfg->max_bytes || !put_word(b, n)) return 0;
      p = reserve_bytes(b, n);
      if (!p || cfg->encode(node->data, p, n, cfg->userdata) != n) return 0;
    }
  }
  return 1;
}

static int decode_item(population *pop, entity *item, list_buffer *b)
{
  const ga_list_config *cfg = pop->data;
  uint32_t lo, hi;
  uint64_t bits;
  int c;
  if (!get_word(b, &lo) || !get_word(b, &hi)) return 0;
  bits = lo | ((uint64_t)hi << 32);
  memcpy(&item->fitness, &bits, sizeof bits);
  for (c = 0; c < pop->num_chromosomes; ++c) {
    DLList *tail = NULL;
    uint32_t count, k;
    if (!get_word(b, &count) || count > (uint32_t)pop->len_chromosomes) return 0;
    for (k = 0; k < count; ++k) {
      uint32_t n;
      void *value;
      if (!get_word(b, &n) || !n || n > cfg->max_bytes || n > b->capacity-b->used)
        return 0;
      value = cfg->decode(b->bytes+b->used, n, cfg->userdata);
      if (!value) return 0;
      b->used += n;
      item->chromosome[c] = link_value(item->chromosome[c], tail, NULL, value);
      tail = tail ? tail->next : item->chromosome[c];
    }
  }
  return 1;
}

static int codec_ready(const population *pop)
{
  const ga_list_config *cfg = configuration(pop);
  return cfg && cfg->encode && cfg->decode && cfg->schema && cfg->max_bytes &&
         !pop->fitness_dimensions && sizeof(double) == 8 && CHAR_BIT == 8;
}

static int write_lists(const population *pop, const entity *item, const char *path)
{
  list_buffer b = {0};
  const ga_list_config *cfg = configuration(pop);
  int i, count, ok = 0;
  FILE *fp;
  if (!path || !codec_ready(pop)) return 0;
  count = item ? 1 : pop->size;
  if (!put_word(&b, 0x5453494c) || !put_word(&b, 1) || !put_word(&b, item ? 1 : 2) ||
      !put_word(&b, cfg->schema) || !put_word(&b, pop->num_chromosomes) ||
      !put_word(&b, pop->len_chromosomes) || !put_word(&b, count)) goto done;
  for (i = 0; i < count; ++i)
    if (!encode_item(pop, item ? item : pop->entity_iarray[i], &b)) goto done;
  fp = fopen(path, "wb");
  if (fp) {
    ok = fwrite(b.bytes, 1, b.used, fp) == b.used;
    if (fclose(fp)) ok = 0;
  }
done:
  free(b.bytes);
  return ok;
}

static int read_lists(population *pop, const char *path, int single)
{
  const ga_list_config *cfg = configuration(pop);
  list_buffer b = {0};
  uint32_t word, count, i;
  int initial, ok = 0;
  long length;
  FILE *fp;
  if (!path || !codec_ready(pop) || (!single && pop->size)) return 0;
  initial = pop->size;
  fp = fopen(path, "rb");
  if (!fp) return 0;
  if (fseek(fp, 0, SEEK_END) || (length = ftell(fp)) < 28 || fseek(fp, 0, SEEK_SET))
    goto done;
  b.capacity = (size_t)length;
  b.bytes = malloc(b.capacity);
  if (!b.bytes || fread(b.bytes, 1, b.capacity, fp) != b.capacity) goto done;
  if (!get_word(&b, &word) || word != 0x5453494c ||
      !get_word(&b, &word) || word != 1 ||
      !get_word(&b, &word) || word != (single ? 1u : 2u) ||
      !get_word(&b, &word) || word != cfg->schema ||
      !get_word(&b, &word) || word != (uint32_t)pop->num_chromosomes ||
      !get_word(&b, &word) || word != (uint32_t)pop->len_chromosomes ||
      !get_word(&b, &count) || (single && count != 1) ||
      count > (b.capacity-b.used)/12 || count > INT_MAX/4) goto done;
  for (i = 0; i < count; ++i)
    if (!decode_item(pop, ga_get_free_entity(pop), &b)) goto done;
  ok = b.used == b.capacity;
done:
  if (fclose(fp)) ok = 0;
  free(b.bytes);
  if (!ok)
    while (pop->size > initial) ga_entity_dereference_by_rank(pop, pop->size-1);
  return ok;
}

GAULFUNC int ga_list_entity_write(const population *pop, const entity *item, const char *path)
{
  return valid(pop, item, 0) && write_lists(pop, item, path);
}

GAULFUNC entity *ga_list_entity_read(population *pop, const char *path)
{
  return read_lists(pop, path, 1) ? pop->entity_iarray[pop->size-1] : NULL;
}

GAULFUNC int ga_list_population_write(const population *pop, const char *path)
{
  return write_lists(pop, NULL, path);
}

GAULFUNC int ga_list_population_read(population *pop, const char *path)
{
  return read_lists(pop, path, 0);
}
