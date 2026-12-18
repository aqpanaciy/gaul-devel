/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_ZDT_H
#define BENCHMARK_ZDT_H
#include <math.h>

enum { ZDT_DIM = 30 };

static double zdt_second(int problem, const double *x)
{
  double sum = 0, g, t;
  int i;
  for (i = 1; i < ZDT_DIM; ++i) sum += x[i];
  g = 1 + 9 * sum / (ZDT_DIM - 1);
  t = x[0] / g;
  if (problem == 2) return g * (1 - t * t);
  if (problem == 3) return g * (1 - sqrt(t) - t * sin(31.41592653589793238 * x[0]));
  return g * (1 - sqrt(t));
}
#endif
