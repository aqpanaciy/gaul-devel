/* Regression tests for GAUL's native population and entity files.
 * Run in an isolated working directory (see run_tests.py). */
#include "gaul.h"

#define CHECK(expr) do { if (!(expr)) { \
  fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); return EXIT_FAILURE; \
  } } while (0)

static boolean same_entity(const population *pop, const entity *a, const entity *b)
  {
  int j;
  if (!a || !b || a->fitness != b->fitness) return FALSE;
  for (j=0; j<pop->num_chromosomes; j++)
    if (memcmp(a->chromosome[j], b->chromosome[j], pop->len_chromosomes))
      return FALSE;
  return TRUE;
  }

/* Corrupt a copy only, then check that a failed read leaves the input
 * untouched and does not append a partial entity to the caller's population. */
static int check_invalid(population *pop, char *source, boolean single)
  {
  unsigned char data[2048], copy[2048], after[2048];
  size_t len, size;
  int i, before = pop->size;
  FILE *fp = fopen(source, "rb");
  CHECK(fp);
  len = fread(data, 1, sizeof(data), fp);
  CHECK(feof(fp) && len > 16);
  CHECK(fclose(fp) == 0);

  for (i=0; i<(single ? 5 : 6); i++)
    {
    memcpy(copy, data, len);
    size = len;
    switch (i)
      {
      case 0: size = 5; break;                  /* short header */
      case 1: size -= 6; break;                 /* short chromosome */
      case 2: copy[len-1] = 'X'; break;         /* invalid END terminator */
      case 3: copy[0] = '?'; break;             /* wrong format */
      case 5:                                   /* invalid final hook ID */
        memset(copy + len - 4 - 4*(sizeof(double)+sizeof(unsigned int)+8) - sizeof(int),
               0x7f, sizeof(int));
        break;
      case 4:                                   /* wrong last payload length */
        memset(copy + len - 4 - 8 - sizeof(unsigned int), 0xff, sizeof(unsigned int));
        break;
      }
    fp = fopen("invalid.dat", "wb");
    CHECK(fp && fwrite(copy, 1, size, fp) == size);
    CHECK(fclose(fp) == 0);
    if (single) CHECK(!ga_entity_read(pop, "invalid.dat"));
    else CHECK(!ga_population_read("invalid.dat"));
    CHECK(pop->size == before);
    fp = fopen("invalid.dat", "rb");
    CHECK(fp && fread(after, 1, sizeof(after), fp) == size);
    CHECK(!memcmp(after, copy, size));
    CHECK(fclose(fp) == 0);
    }
  return EXIT_SUCCESS;
  }

/* Exercise the other fixed-width built-in codecs, including a non-byte
 * aligned bitstring. */
#define NEW_POP(kind) ga_genesis_##kind(1, 1, 13, NULL, NULL, NULL, NULL, \
    NULL, ga_seed_##kind##_zero, NULL, NULL, NULL, NULL, NULL, NULL, NULL)

static int check_codec(population *pop, size_t width)
  {
  population *saved;
  gaulbyte *before, *after;
  int i;
  CHECK(pop && ga_population_seed(pop) && pop->size == 1);
  before = pop->entity_iarray[0]->chromosome[0];
  if (!width) ga_bit_set(before, 12);
  else before[0] = 1;
  CHECK(ga_population_write(pop, "codec.dat"));
  saved = ga_population_read("codec.dat");
  CHECK(saved && saved->size == 1 && saved->len_chromosomes == 13);
  after = saved->entity_iarray[0]->chromosome[0];
  if (width) CHECK(!memcmp(before, after, width * 13));
  else
    for (i=0; i<13; i++) CHECK(ga_bit_get(before, i) == ga_bit_get(after, i));
  ga_extinction(saved);
  ga_extinction(pop);
  return EXIT_SUCCESS;
  }

int main(void)
  {
  static const unsigned char values[] = {0x0a, 0x0d, 0x1a, 0x00};
  population *pop, *loaded;
  entity *joe, *copy;
  int i;

  pop = ga_genesis_char(5, 2, sizeof(values), NULL, NULL, NULL, NULL,
                        NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
  CHECK(pop);
  for (i=0; i<4; i++)
    {
    joe = ga_get_free_entity(pop);
    joe->fitness = 10.25 - i;
    memcpy(joe->chromosome[0], values, sizeof(values));
    memset(joe->chromosome[1], i, sizeof(values));
    }

  CHECK(ga_population_write(pop, "population.dat"));
  loaded = ga_population_read("population.dat");
  CHECK(loaded && loaded->size == pop->size && loaded->stable_size == pop->stable_size);
  CHECK(loaded->num_chromosomes == pop->num_chromosomes);
  CHECK(loaded->len_chromosomes == pop->len_chromosomes);
  for (i=0; i<pop->size; i++)
    CHECK(same_entity(pop, pop->entity_iarray[i], loaded->entity_iarray[i]));

  joe = pop->entity_iarray[1];
  CHECK(ga_entity_write(pop, joe, "entity.dat"));
  copy = ga_entity_read(loaded, "entity.dat");
  CHECK(loaded->size == pop->size + 1 && same_entity(pop, joe, copy));
  CHECK(check_invalid(loaded, "population.dat", FALSE) == EXIT_SUCCESS);
  CHECK(check_invalid(loaded, "entity.dat", TRUE) == EXIT_SUCCESS);
  CHECK(!ga_population_write(pop, "missing-directory/pop.dat"));
  CHECK(!ga_entity_write(pop, joe, "missing-directory/entity.dat"));
  CHECK(!ga_population_read("missing-directory/pop.dat"));
  CHECK(!ga_entity_read(loaded, "missing-directory/entity.dat"));
  ga_extinction(loaded);
  ga_extinction(pop);
  CHECK(check_codec(NEW_POP(integer), sizeof(int)) == EXIT_SUCCESS);
  CHECK(check_codec(NEW_POP(boolean), sizeof(boolean)) == EXIT_SUCCESS);
  CHECK(check_codec(NEW_POP(double), sizeof(double)) == EXIT_SUCCESS);
  CHECK(check_codec(NEW_POP(bitstring), 0) == EXIT_SUCCESS);
  puts("Population, entity and invalid file checks passed.");
  return EXIT_SUCCESS;
  }
