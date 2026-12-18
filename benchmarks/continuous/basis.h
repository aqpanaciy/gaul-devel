/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_BASIS_H
#define BENCHMARK_BASIS_H
#include "rotation.h"

typedef struct { double row[ROT_DIM][ROT_DIM]; } frame;

int covariance_frame(frame *axes, const double **points, int count, int n);
void project_step(double *x, const double *delta, const frame *axes,
                  const int *mask, int n);
#endif
