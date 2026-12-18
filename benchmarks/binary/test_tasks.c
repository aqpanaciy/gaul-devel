/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "tasks.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", \
    __FILE__, __LINE__, #test); return 1; } } while (0)

int main(void)
{
  char bits[257];
  const int trap[] = {4, 3, 2, 1, 0, 5};
  int value, i, task;
  for (value = 0; value < 256; ++value) {
    int ones = 0;
    for (i = 0; i < 8; ++i) {
      bits[i] = (value & (1 << i)) ? '1' : '0';
      ones += bits[i] == '1';
    }
    bits[8] = 0;
    CHECK(binary_score(ONEMAX, bits, 8) == ones);
    CHECK(binary_score(LEADINGONES, bits, 8) == (int)strspn(bits, "1"));
    CHECK(binary_score(ROYALROAD8, bits, 8) == (value == 255 ? 8 : 0));
    if (value < 32) {
      bits[5] = 0;
      CHECK(binary_score(TRAP5, bits, 5) == trap[ones]);
    }
  }
  for (task = ONEMAX; task <= TRAP5; ++task) {
    CHECK(binary_score(task, NULL, 1) == -1);
    CHECK(binary_score(task, "", 0) == -1);
    CHECK(binary_score(task, "000000000x000000000000000000000000000000", 40) == -1);
    CHECK(binary_score(task, "1", 40) == -1);
    CHECK(binary_score(task, "11111111111111111111111111111111111111111", 40) == -1);
    for (i = 1; i <= 256; ++i) {
      if (!binary_dimension(task, i)) continue;
      bits[i] = 0;
      memset(bits, '0', i);
      CHECK(binary_score(task, bits, i) == (task == TRAP5 ? 4 * (i / 5) : 0));
      memset(bits, '1', i);
      CHECK(binary_score(task, bits, i) == i);
    }
  }
  CHECK(binary_score(ROYALROAD8, "11111111111111110000000000000000", 32) == 16);
  CHECK(binary_score(TRAP5, "111110000011110", 15) == 9);
  CHECK(binary_score(TRAP5, "111111", 6) == -1);
  CHECK(binary_score(ROYALROAD8, "111111111", 9) == -1);
  return 0;
}
