/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Private framing for LIST 1 and TREE 1. Each translation unit supplies
 * its magic, configuration and payload handlers. Stage before opening. */
typedef struct {
  gaulbyte *bytes;
  size_t used, capacity;
} record_buffer;

static gaulbyte *reserve_bytes(record_buffer *b, size_t n)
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

static int put_word(record_buffer *b, uint32_t value)
{
  int i;
  gaulbyte *p = reserve_bytes(b, 4);
  if (!p) return 0;
  for (i = 0; i < 4; ++i) p[i] = (gaulbyte)(value >> (8*i));
  return 1;
}

static int get_word(record_buffer *b, uint32_t *value)
{
  int i;
  if (b->capacity-b->used < 4) return 0;
  *value = 0;
  for (i = 0; i < 4; ++i) *value |= (uint32_t)b->bytes[b->used++] << (8*i);
  return 1;
}

static int encode_item(const population *, const entity *, record_buffer *);
static int decode_item(population *, entity *, record_buffer *);
static int write_limits(const population *, record_buffer *);
static int read_limits(const population *, record_buffer *);

static int codec_ready(const population *pop)
{
  const ga_list_config *cfg = value_config(pop);
  return cfg && cfg->encode && cfg->decode && cfg->schema && cfg->max_bytes &&
         !pop->fitness_dimensions && sizeof(double) == 8 && CHAR_BIT == 8;
}

static int write_records(const population *pop, const entity *item, const char *path)
{
  record_buffer b = {0};
  const ga_list_config *cfg = value_config(pop);
  int i, count, ok = 0;
  FILE *fp;
  if (!path || !codec_ready(pop)) return 0;
  count = item ? 1 : pop->size;
  if (!put_word(&b, RECORD_MAGIC) || !put_word(&b, 1) || !put_word(&b, item ? 1 : 2) ||
      !put_word(&b, cfg->schema) || !put_word(&b, pop->num_chromosomes) ||
      !put_word(&b, pop->len_chromosomes) || !put_word(&b, count) || !write_limits(pop, &b)) goto done;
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

static int read_records(population *pop, const char *path, int single)
{
  const ga_list_config *cfg = value_config(pop);
  record_buffer b = {0};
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
  if (!get_word(&b, &word) || word != RECORD_MAGIC ||
      !get_word(&b, &word) || word != 1 ||
      !get_word(&b, &word) || word != (single ? 1u : 2u) ||
      !get_word(&b, &word) || word != cfg->schema ||
      !get_word(&b, &word) || word != (uint32_t)pop->num_chromosomes ||
      !get_word(&b, &word) || word != (uint32_t)pop->len_chromosomes ||
      !get_word(&b, &count) || (single && count != 1) ||
      count > (b.capacity-b.used)/12 || count > INT_MAX/4 || !read_limits(pop, &b)) goto done;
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
