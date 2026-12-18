/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <math.h>
#include "basis.h"

/* Accumulate the eigenvectors as rows. Scaling the scatter matrix by
 * its trace keeps the stopping tolerance independent of population size. */
int covariance_frame(frame *axes, const double **points, int count, int n)
{
  double mean[ROT_DIM] = {0}, a[ROT_DIM][ROT_DIM] = {{0}}, trace = 0;
  int i, j, k;
  for (k = 0; k < count; ++k)
    for (i = 0; i < n; ++i) mean[i] += points[k][i];
  for (i = 0; i < n; ++i) mean[i] /= count;
  for (k = 0; k < count; ++k)
    for (i = 0; i < n; ++i)
      for (j = 0; j <= i; ++j)
        a[i][j] += (points[k][i]-mean[i]) * (points[k][j]-mean[j]);
  for (i = 0; i < n; ++i) {
    trace += a[i][i];
    for (j = 0; j < n; ++j) axes->row[i][j] = i == j;
  }
  if (trace == 0) return 1;
  for (i = 0; i < n; ++i)
    for (j = 0; j <= i; ++j) {
      a[i][j] /= trace;
      a[j][i] = a[i][j];
    }
  return diagonalize(axes, a, n);
}

int diagonalize(frame *axes, double a[][ROT_DIM], int n)
{
  int i, j, k, sweep;
  for (sweep = 0; sweep < 50; ++sweep) {
    int changed = 0;
    for (i = 0; i < n; ++i)
      for (j = i+1; j < n; ++j) {
        double angle, c, s, off = a[i][j];
        if (fabs(off) <= 1e-14) continue;
        changed = 1;
        angle = .5 * atan2(2*off, a[i][i]-a[j][j]);
        c = cos(angle);
        s = sin(angle);
        for (k = 0; k < n; ++k) {
          double u = axes->row[i][k], v = axes->row[j][k];
          axes->row[i][k] = c*u + s*v;
          axes->row[j][k] = c*v - s*u;
          if (k != i && k != j) {
            u = a[i][k];
            v = a[j][k];
            a[i][k] = a[k][i] = c*u + s*v;
            a[j][k] = a[k][j] = c*v - s*u;
          }
        }
        {
          double u = a[i][i], v = a[j][j];
          a[i][i] = c*c*u + 2*c*s*off + s*s*v;
          a[j][j] = s*s*u - 2*c*s*off + c*c*v;
          a[i][j] = a[j][i] = 0;
        }
      }
    if (!changed) return 1;
  }
  return 0;
}

/* Add only the selected components of donor minus target. */
void project_step(double *x, const double *delta, const frame *axes,
                  const int *mask, int n)
{
  int i, j;
  for (i = 0; i < n; ++i)
    if (mask[i]) {
      double dot = 0;
      for (j = 0; j < n; ++j) dot += axes->row[i][j] * delta[j];
      for (j = 0; j < n; ++j) x[j] += axes->row[i][j] * dot;
    }
}
