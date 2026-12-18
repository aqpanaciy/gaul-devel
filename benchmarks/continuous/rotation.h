/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_ROTATION_H
#define BENCHMARK_ROTATION_H
#include "tasks.h"

#ifdef BENCHMARK_WIDE
enum { ROT_DIM = 100 };
#else
enum { ROT_DIM = 20 };
#endif
typedef struct {
  double q[ROT_DIM][ROT_DIM], weight[ROT_DIM];
  int ellipsoid;
} rotation;

int read_rotation(rotation *r, const real_task *task, int ellipsoid);
double rotated_value(const rotation *r, const real_task *task, const double *x);
double monotonic_seconds(void);
#endif
