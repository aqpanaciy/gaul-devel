/* Run the same executable with the reference and replacement libraries.
 * Native files and random_state must stay within a single ABI. */
#include <gaul.h>
#include <stdio.h>
#include <string.h>

static int save(void)
{
  FILE *fp;
  random_state state;
  population *pop = ga_genesis_char(2, 1, 4, NULL, NULL, NULL, NULL,
      NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
  entity *item;
  if (!pop) return 1;
  item = ga_get_free_entity(pop);
  if (!item) return 1;
  item->fitness = 10.25;
  memcpy(item->chromosome[0], "\n\r\032\0", 4);
  if (!ga_population_write(pop, "population.dat") ||
      !ga_entity_write(pop, item, "entity.dat")) return 1;
  ga_extinction(pop);

  random_seed(12345678);
  random_rand();
  state = random_get_state();
  fp = fopen("state.bin", "wb");
  if (!fp || fwrite(&state, sizeof state, 1, fp) != 1 || fclose(fp)) return 1;
  printf("%u\n", random_rand());
  return 0;
}

static int load(void)
{
  FILE *fp;
  random_state state;
  population *pop = ga_population_read("population.dat");
  entity *item;
  int i;
  if (!pop || pop->size != 1 || pop->len_chromosomes != 4 ||
      pop->num_chromosomes != 1) return 1;
  item = ga_entity_read(pop, "entity.dat");
  if (!item || pop->size != 2) return 1;
  for (i = 0; i < 2; ++i) {
    item = pop->entity_iarray[i];
    if (item->fitness != 10.25 || memcmp(item->chromosome[0], "\n\r\032\0", 4))
      return 1;
  }
  ga_extinction(pop);

  fp = fopen("state.bin", "rb");
  if (!fp || fread(&state, sizeof state, 1, fp) != 1 || fclose(fp)) return 1;
  random_set_state(state);
  printf("%u\n", random_rand());
  return 0;
}

int main(int argc, char **argv)
{
  if (argc == 2 && !strcmp(argv[1], "version")) {
    /* The tag's consumer short-circuits before decoding on a minor bump. */
    gaulbyte data[16] = {0};
    ga_bit_encode_gray_real(data, 0, 64, 64, -0.375);
    if (ga_bit_decode_gray_real(data, 0, 64, 64) != -0.375) return 1;
    printf("%s %d.%d-%d\n", GA_VERSION_STRING, ga_get_major_version(),
           ga_get_minor_version(), ga_get_patch_version());
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "write")) return save();
  if (argc == 2 && !strcmp(argv[1], "read")) return load();
  return 2;
}
