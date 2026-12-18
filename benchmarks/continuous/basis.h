/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_BASIS_H
#define BENCHMARK_BASIS_H
#include "rotation.h"

typedef struct { double row[ROT_DIM][ROT_DIM]; } frame;
int diagonalize(frame *axes, double a[][ROT_DIM], int n);
typedef double (*probe_fn)(const double *, void *);
enum stencil { CENTRAL_DIFF, DIRECTION_DIFF, FORWARD_MIXED };
void curvature(frame *matrix, const double *anchor, int n, double h,
               int stencil, probe_fn evaluate, void *context);
void successful_step(frame *history, const double *parent, const double *child, int n);
int estimate_frame(frame *axes, const frame *matrix, int n);
double alignment(const frame *axes, const rotation *rot, int n);

int covariance_frame(frame *axes, const double **points, int count, int n);
void project_step(double *x, const double *delta, const frame *axes,
                  const int *mask, int n);
#endif
