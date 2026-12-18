/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <math.h>
#include "basis.h"

/* Accumulate an unscaled Hessian. Every term has the same h^2 factor. */
void curvature(frame *matrix, const double *anchor, int n, double h,
               int stencil, probe_fn evaluate, void *context)
{
  double x[ROT_DIM], diag[ROT_DIM], positive[ROT_DIM], center = evaluate(anchor, context);
  int i, j;
  for (i = 0; i < n; ++i) x[i] = anchor[i];
  for (i = 0; i < n; ++i) {
    double plus, minus;
    x[i] = anchor[i] + h;
    plus = evaluate(x, context);
    positive[i] = plus;
    x[i] = anchor[i] - h;
    minus = evaluate(x, context);
    x[i] = anchor[i];
    diag[i] = (plus-center) + (minus-center);
    matrix->row[i][i] += diag[i];
    for (j = 0; j < i; ++j) {
      double mixed;
      x[i] += h;
      x[j] += h;
      plus = evaluate(x, context);
      if (stencil != FORWARD_MIXED) {
        x[i] = anchor[i] - h;
        x[j] = anchor[j] - h;
        minus = evaluate(x, context);
      }
      if (stencil == FORWARD_MIXED) {
        mixed = (plus-positive[i]) - (positive[j]-center);
      } else if (stencil == DIRECTION_DIFF) {
        mixed = .5 * ((plus-center) + (minus-center) - diag[i] - diag[j]);
      } else {
        double a, b;
        x[i] = anchor[i] + h;
        a = evaluate(x, context);
        x[i] = anchor[i] - h;
        x[j] = anchor[j] + h;
        b = evaluate(x, context);
        mixed = .25 * ((plus-a) + (minus-b));
      }
      matrix->row[i][j] += mixed;
      matrix->row[j][i] += mixed;
      x[i] = anchor[i];
      x[j] = anchor[j];
    }
  }
}

/* Exponential average of outer products of normalized accepted steps. */
void successful_step(frame *history, const double *parent, const double *child, int n)
{
  double v[ROT_DIM], norm = 0;
  int i, j;
  for (i = 0; i < n; ++i) {
    v[i] = child[i] - parent[i];
    norm += v[i]*v[i];
  }
  if (norm < 1e-280) return;
  for (i = 0; i < n; ++i)
    for (j = 0; j < n; ++j)
      history->row[i][j] = .999*history->row[i][j] + .001*(v[i]*v[j]/norm);
}

int estimate_frame(frame *axes, const frame *matrix, int n)
{
  double a[ROT_DIM][ROT_DIM], scale = 0;
  int i, j;
  for (i = 0; i < n; ++i)
    for (j = 0; j < n; ++j) {
      axes->row[i][j] = i == j;
      if (fabs(matrix->row[i][j]) > scale) scale = fabs(matrix->row[i][j]);
    }
  if (!scale) return 1;
  for (i = 0; i < n; ++i)
    for (j = 0; j < n; ++j) a[i][j] = matrix->row[i][j]/scale;
  return diagonalize(axes, a, n);
}

/* Diagnostic only. Fourth powers ignore signs and axis ordering. */
double alignment(const frame *axes, const rotation *rot, int n)
{
  double score = 0;
  int i, j, k;
  for (i = 0; i < n; ++i)
    for (j = 0; j < n; ++j) {
      double dot = 0;
      for (k = 0; k < n; ++k) dot += axes->row[i][k] * rot->q[j][k];
      score += dot*dot*dot*dot;
    }
  return score/n;
}
