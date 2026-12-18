/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#else
#include <windows.h>
#endif
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "rotation.h"

double monotonic_seconds(void)
{
#ifdef _WIN32
  static LARGE_INTEGER frequency;
  LARGE_INTEGER now;
  if (!frequency.QuadPart && !QueryPerformanceFrequency(&frequency)) exit(EXIT_FAILURE);
  if (!QueryPerformanceCounter(&now)) exit(EXIT_FAILURE);
  return (double)now.QuadPart / frequency.QuadPart;
#else
  struct timespec now;
  if (clock_gettime(CLOCK_MONOTONIC, &now)) exit(EXIT_FAILURE);
  return now.tv_sec + 1e-9 * now.tv_nsec;
#endif
}

double rotated_value(const rotation *r, const real_task *task, const double *x)
{
  double center = task->function == ROSENBROCK ? 1 : 0;
  double y[ROT_DIM], sum = 0;
  int i, j;
  real_task transformed = *task;
  for (i = 0; i < task->n; ++i) {
    double v = 0;
    for (j = 0; j < task->n; ++j) v += r->q[i][j] * (x[j] - center);
    y[i] = center + v;
    if (r->ellipsoid) sum += r->weight[i] * v * v;
  }
  if (r->ellipsoid) return sum;
  /* Only the search point is box constrained. Never clip transformed axes. */
  transformed.lo = -DBL_MAX;
  transformed.hi = DBL_MAX;
  return real_value(&transformed, y, task->n);
}

int read_rotation(rotation *r, const real_task *task, int ellipsoid)
{
  int i, j, k, n = task->n;
  double optimum[ROT_DIM];
  if (n > ROT_DIM) return 0;
  r->ellipsoid = ellipsoid;
  for (i = 0; i < n; ++i) {
    optimum[i] = task->function == ROSENBROCK ? 1 : 0;
    r->weight[i] = pow(1e6, (double)i / (n-1));
    for (j = 0; j < n; ++j)
      if (scanf("%lf", &r->q[i][j]) != 1 || !isfinite(r->q[i][j])) return 0;
    for (j = 0; j <= i; ++j) {
      double dot = 0;
      for (k = 0; k < n; ++k) dot += r->q[i][k] * r->q[j][k];
      if (!(fabs(dot - (i == j)) < 1e-12)) return 0;
    }
  }
  return rotated_value(r, task, optimum) == 0;
}
