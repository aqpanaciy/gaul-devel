/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <math.h>
#include "basis.h"

int main(void)
{
  /* Translated cloud with principal direction (1,1) and a null axis. */
  const double a[] = {5, 6, 1}, b[] = {1, 2, 1};
  const double c[] = {4, 3, 1}, d[] = {2, 5, 1};
  const double *points[] = {a, b, c, d};
  const double *flat[] = {a, a};
  const double step[] = {2, 0, 3};
  int mask[] = {0, 0, 0};
  double x[] = {1, 2, 3};
  frame axes;
  int i, j, k, principal = -1;
  if (!covariance_frame(&axes, points, 4, 3)) return 1;
  for (i = 0; i < 3; ++i) {
    for (j = 0; j < 3; ++j) {
      double dot = 0;
      for (k = 0; k < 3; ++k) dot += axes.row[i][k] * axes.row[j][k];
      if (!(fabs(dot - (i == j)) < 1e-12)) return 2;
    }
    if (fabs(axes.row[i][0] + axes.row[i][1]) > 1.4) principal = i;
  }
  if (principal < 0) return 3;
  mask[principal] = 1;
  project_step(x, step, &axes, mask, 3);
  if (!(fabs(x[0]-2) < 1e-12 && fabs(x[1]-3) < 1e-12 && x[2] == 3)) return 4;
  for (i = 0; i < 3; ++i) mask[i] = i != principal;
  project_step(x, step, &axes, mask, 3);
  if (!(fabs(x[0]-3) < 1e-12 && fabs(x[1]-2) < 1e-12 && x[2] == 6)) return 5;
  if (!covariance_frame(&axes, flat, 2, 3)) return 6;
  for (i = 0; i < 3; ++i)
    for (j = 0; j < 3; ++j)
      if (axes.row[i][j] != (i == j)) return 7;
  return 0;
}
