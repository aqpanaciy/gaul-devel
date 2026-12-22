/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GAUL_LOCAL_INTERNAL_H
#define GAUL_LOCAL_INTERNAL_H
#include "gaul.h"

typedef enum {
  LOCAL_START, LOCAL_VERTICES, LOCAL_REFLECT, LOCAL_EXPAND,
  LOCAL_OUTSIDE, LOCAL_INSIDE, LOCAL_SHRINK, LOCAL_AXIS
} local_phase;

typedef struct {
  double *x;
  double value;
} local_vertex;

struct ga_local_context {
  ga_local_options opt;
  ga_local_method method;
  ga_pso_objective objective;
  void *userdata;
  ga_pso_status terminal;
  ga_pso_result own, *result;
  size_t dim, index;
  double step;
  double *lo, *hi, *best, *probe;
  local_phase phase;
  /* Hill uses one signed step and a failure bit per coordinate. */
  double *delta;
  unsigned char *failed;
  /* Simplex retains its trial geometry across evaluation boundaries. */
  local_vertex *vertices;
  double *centroid, *reflected, reflection;
  random_state builtin;
  ga_mt19937 *mt;
};
#endif
