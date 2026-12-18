/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_REAL_TASKS_H
#define BENCHMARK_REAL_TASKS_H

typedef enum { SPHERE, ROSENBROCK, RASTRIGIN, ACKLEY } real_function;
typedef struct {
  real_function function;
  int n;
  double lo, hi;
} real_task;

int real_init(real_task *task, const char *name, int n);
int real_clip(const real_task *task, double *x);
double real_value(const real_task *task, const double *x, int n);

#endif
