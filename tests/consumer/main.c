#include <gaul.h>

int main(void)
{
  gaulbyte data[16] = {0};
  uint32_t word;
  ga_mt19937 *rng;
  random_init();
  rng = ga_mt19937_create(5489u);
  if (!rng) return 1;
  if (!ga_mt19937_next(rng, &word) || word != 3499211612u) {
    ga_mt19937_destroy(rng);
    return 1;
  }
  ga_mt19937_destroy(rng);
  if (random_rand() != 2697212993u) return 1;
  ga_bit_encode_gray_real(data, 0, 64, 64, -0.375);
  printf("GAUL %s, pointer %zu, long %zu, size_t %zu\n",
         GA_VERSION_STRING, sizeof(void *), sizeof(long), sizeof(size_t));
  return ga_get_major_version() != GA_MAJOR_VERSION ||
         ga_get_minor_version() != GA_MINOR_VERSION ||
         ga_get_patch_version() != GA_PATCH_VERSION ||
         ga_bit_decode_gray_real(data, 0, 64, 64) != -0.375;
}
