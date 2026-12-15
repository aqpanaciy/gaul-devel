#include <gaul.h>

int main(void)
{
  gaulbyte data[16] = {0};
  ga_bit_encode_gray_real(data, 0, 64, 64, -0.375);
  printf("GAUL %s, pointer %zu, long %zu, size_t %zu\n",
         GA_VERSION_STRING, sizeof(void *), sizeof(long), sizeof(size_t));
  return ga_get_major_version() != GA_MAJOR_VERSION ||
         ga_get_minor_version() != GA_MINOR_VERSION ||
         ga_get_patch_version() != GA_PATCH_VERSION ||
         ga_bit_decode_gray_real(data, 0, 64, 64) != -0.375;
}
