/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "tasks.h"
#include <string.h>

binary_task binary_lookup(const char *name)
{
  if (!strcmp(name, "onemax")) return ONEMAX;
  if (!strcmp(name, "leadingones")) return LEADINGONES;
  if (!strcmp(name, "royalroad8")) return ROYALROAD8;
  if (!strcmp(name, "trap5")) return TRAP5;
  return INVALID_TASK;
}

int binary_dimension(binary_task task, int n)
{
  if (task == TRAP5) return n == 30 || n == 65 || n == 130 || n == 255;
  return task >= ONEMAX && task <= ROYALROAD8 &&
         (n == 32 || n == 64 || n == 128 || n == 256);
}

int binary_score(binary_task task, const char *bits, int n)
{
  int i, score = 0, ones = 0;
  int width = task == TRAP5 ? 5 : 8;
  if (!bits || n <= 0 || task < ONEMAX || task > TRAP5 ||
      ((task == TRAP5 || task == ROYALROAD8) && n % width)) return -1;
  for (i = 0; i < n; ++i) {
    if (bits[i] != '0' && bits[i] != '1') return -1;
    if (task == ONEMAX) score += bits[i] == '1';
    else if (task == LEADINGONES) {
      if (score == i && bits[i] == '1') ++score;
    } else {
      ones += bits[i] == '1';
      if ((i + 1) % width == 0) {
        if (ones == width) score += width;
        else if (task == TRAP5) score += 4 - ones;
        ones = 0;
      }
    }
  }
  return bits[n] == '\0' ? score : -1;
}
