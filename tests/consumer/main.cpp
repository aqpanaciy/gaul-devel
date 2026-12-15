#include <gaul.h>
#include <iostream>

int main()
{
  gaulbyte data[16] = {};
  ga_bit_encode_gray_real(data, 0, 64, 64, -0.375);
  boolean valid = ga_bit_decode_gray_real(data, 0, 64, 64) == -0.375;
  std::cout << "GAUL " << ga_get_major_version() << std::endl;
  return valid && ga_get_major_version() == GA_MAJOR_VERSION ? 0 : 1;
}
