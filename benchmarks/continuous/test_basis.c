/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <math.h>
#include "basis.h"

static double saddle(const double *x, void *count)
{
  ++*(int *)count;
  return x[0]*x[0] + x[1]*x[1] - 4*x[0]*x[1];
}

static int recovery_test(void)
{
  const double anchor[] = {2, -3}, endpoint[] = {3, -2};
  rotation reference = {0};
  frame history = {0}, axes;
  int mode;
  reference.q[0][0] = reference.q[1][0] = sqrt(.5);
  reference.q[0][1] = -sqrt(.5);
  reference.q[1][1] = sqrt(.5);
  for (mode = CENTRAL_DIFF; mode <= FORWARD_MIXED; ++mode) {
    frame matrix = {0};
    const int expected[] = {9, 7, 6};
    int calls = 0;
    curvature(&matrix, anchor, 2, .5, mode, saddle, &calls);
    if (calls != expected[mode] || matrix.row[0][0] != .5 ||
        matrix.row[1][1] != .5 || matrix.row[0][1] != -1 ||
        matrix.row[1][0] != -1) return 7;
    if (!estimate_frame(&axes, &matrix, 2) ||
        !(fabs(alignment(&axes, &reference, 2)-1) < 1e-12)) return 8;
  }
  successful_step(&history, anchor, anchor, 2);
  if (!estimate_frame(&axes, &history, 2) ||
      !(fabs(alignment(&axes, &reference, 2)-.5) < 1e-12)) return 9;
  successful_step(&history, anchor, endpoint, 2);
  if (!estimate_frame(&axes, &history, 2) ||
      !(fabs(alignment(&axes, &reference, 2)-1) < 1e-12)) return 10;
  return 0;
}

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
  return recovery_test();
}
