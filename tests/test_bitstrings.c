/**********************************************************************
  test_bitstrings.c
 **********************************************************************

  test_bitstrings - Test GAUL bitstring routines.
  Copyright ©2003, Stewart Adcock <stewart@linux-domain.com>
  All rights reserved.

  The latest version of this program should be available at:
  http://gaul.sourceforge.net/

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.  Alternatively, if your project
  is incompatible with the GPL, I will probably agree to requests
  for permission to use the terms of any other license.

  This program is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY WHATSOEVER.

  A full copy of the GNU General Public License should be in the file
  "COPYING" provided with this distribution; if not, see:
  http://www.gnu.org/

 **********************************************************************

  Synopsis:	Test GAUL bitstring routines.

 **********************************************************************/

/*
 * Includes
 */
#include "gaul.h"
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
  fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); return FALSE; \
  } } while (0)

typedef void (*encoder)(gaulbyte *, int, int, int, double);
typedef double (*decoder)(gaulbyte *, int, int, int);

static boolean check_format(encoder encode, decoder decode, boolean gray)
  {
  static const int widths[] = {2, 4, 31, 32, 53, 54, 63, 64};
  static const int invalid[] = {-1, 0, 1, 65, INT_MAX};
  static const double values[] = {0, 1, -1, 0.1, -0.1, 0.75, -0.999999,
                                  DBL_MIN, -DBL_MIN, DBL_MAX, -DBL_MAX};
  gaulbyte bits[18], guard[18];
  size_t i, j;
  int k, power;
  double value, result, step;
  const char *pattern = gray ? "10011101" : "11101001";

  /* -0.375 = -0.75 * 2^-1. Each four-bit field has its own sign.
   * Check both directions independently at a non-byte-aligned offset. */
  memset(bits, 0, sizeof(bits));
  for (k=0; k<8; k++)
    if (pattern[k] == '1') ga_bit_set(bits, 3+k);
  CHECK(decode(bits, 3, 4, 4) == -0.375);
  memset(bits, 0xff, sizeof(bits));
  encode(bits, 3, 4, 4, -0.375);
  for (k=0; k<8; k++)
    CHECK(ga_bit_get(bits, 3+k) == (pattern[k] == '1'));
  CHECK(ga_bit_get(bits, 2) && ga_bit_get(bits, 11));
  encode(bits, 3, 4, 4, -0.7);
  CHECK(decode(bits, 3, 4, 4) == -0.75);
  encode(bits, 3, 4, 4, -0.99);
  CHECK(decode(bits, 3, 4, 4) == -0.875);

  for (i=0; i<sizeof(widths)/sizeof(widths[0]); i++)
    {
    int m = widths[i];
    for (j=0; j<sizeof(values)/sizeof(values[0]); j++)
      {
      value = values[j];
      encode(bits, 3, m, 64, value);
      result = decode(bits, 3, m, 64);
      CHECK(isfinite(result));
      frexp(value, &power);
      if (value == 0 || m-1 >= DBL_MANT_DIG)
        CHECK(result == value);
      else
        {
        step = ldexp(1.0, power-(m-1));
        CHECK(fabs(result-value) < step);
        }
      }
    encode(bits, 3, 64, m, -0.375);
    CHECK(decode(bits, 3, 64, m) == -0.375);
    }
  value = ldexp(1.0, DBL_MIN_EXP-DBL_MANT_DIG);
  encode(bits, 3, 64, 12, value);
  CHECK(decode(bits, 3, 64, 12) == value);

  /* Invalid requests must not partially overwrite the caller's bits. */
  memset(guard, 0xa5, sizeof(guard));
  memcpy(bits, guard, sizeof(bits));
  for (i=0; i<sizeof(invalid)/sizeof(invalid[0]); i++)
    {
    errno = 0;
    encode(bits, 0, invalid[i], 4, 1);
    CHECK(errno == EINVAL);
    encode(bits, 0, 4, invalid[i], 1);
    CHECK(decode(bits, 0, invalid[i], 4) == 0 && errno == EINVAL);
    CHECK(decode(bits, 0, 4, invalid[i]) == 0 && errno == EINVAL);
    }
  encode(bits, -1, 4, 4, 1);
  encode(bits, INT_MAX, 4, 4, 1);
  CHECK(decode(NULL, 0, 4, 4) == 0 && errno == EINVAL);
  encode(bits, 0, 4, 2, 2.0);
  CHECK(errno == ERANGE);
  encode(bits, 0, 4, 2, 0.125);
  CHECK(errno == ERANGE);
  encode(bits, 0, 4, 4, INFINITY);
  CHECK(errno == EDOM);
  encode(bits, 0, 4, 4, NAN);
  CHECK(errno == EDOM && !memcmp(guard, bits, sizeof(bits)));

  /* A mutation can create an exponent far wider than int. */
  encode(bits, 0, 64, 64, -0.5);
  ga_bit_set(bits, 65);
  CHECK(decode(bits, 0, 64, 64) == -DBL_MAX && errno == ERANGE);
  ga_bit_set(bits, 64);
  if (gray) ga_bit_clear(bits, 65);
  if (gray) ga_bit_set(bits, 66);
  CHECK(decode(bits, 0, 64, 64) == 0 && errno == ERANGE);
  return TRUE;
  }

int main(void)
  {
  gaulbyte bits[8] = {0};
  ga_bit_encode_binary_int(bits, 0, 64, INT_MIN);
  if (ga_bit_decode_binary_int(bits, 0, 64) != INT_MIN) return EXIT_FAILURE;
  ga_bit_encode_gray_int(bits, 0, 64, INT_MIN);
  if (ga_bit_decode_gray_int(bits, 0, 64) != INT_MIN) return EXIT_FAILURE;
  if (!check_format(ga_bit_encode_binary_real, ga_bit_decode_binary_real, FALSE) ||
      !check_format(ga_bit_encode_gray_real, ga_bit_decode_gray_real, TRUE))
    return EXIT_FAILURE;
  return ga_bit_test() ? EXIT_SUCCESS : EXIT_FAILURE;
  }
