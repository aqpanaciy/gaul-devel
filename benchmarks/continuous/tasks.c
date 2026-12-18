/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "tasks.h"
#include <math.h>
#include <string.h>

int real_init(real_task *t, const char *name, int n)
{
  if (n != 2 && n != 5 && n != 10 && n != 20) {
#ifdef BENCHMARK_WIDE
    if (n != 40 && n != 80 && n != 100) return 0;
#else
    return 0;
#endif
  }
  t->n = n;
  if (!strcmp(name, "sphere")) t->function = SPHERE;
  else if (!strcmp(name, "rosenbrock")) t->function = ROSENBROCK;
  else if (!strcmp(name, "rastrigin")) t->function = RASTRIGIN;
  else if (!strcmp(name, "ackley")) t->function = ACKLEY;
  else return 0;
  t->hi = t->function == ACKLEY ? 32.768 : t->function == ROSENBROCK ? 10 : 5.12;
  t->lo = t->function == ROSENBROCK ? -5 : -t->hi;
  return 1;
}

int real_clip(const real_task *t, double *x)
{
  int i, repairs = 0;
  for (i = 0; i < t->n; ++i) {
    if (!isfinite(x[i])) return -1;
    if (x[i] < t->lo || x[i] > t->hi) {
      x[i] = x[i] < t->lo ? t->lo : t->hi;
      ++repairs;
    }
  }
  return repairs;
}

double real_value(const real_task *t, const double *x, int n)
{
  const double tau = 6.28318530717958647693;
  int i;
  double sum = 0, waves = 0;
  if (!x || n != t->n) return NAN;
  for (i = 0; i < n; ++i) {
    double a = x[i];
    if (!isfinite(a) || a < t->lo || a > t->hi) return NAN;
    if (t->function == ROSENBROCK) {
      if (i + 1 < n) {
        double d = x[i+1] - a*a;
        sum += 100*d*d + (1-a)*(1-a);
      }
    } else {
      sum += a*a;
      if (t->function != SPHERE) waves += cos(tau*a);
    }
  }
  if (t->function == RASTRIGIN) return sum + 10*(n-waves);
  if (t->function == ACKLEY)
    return 20*(1-exp(-0.2*sqrt(sum/n))) + (exp(1.0)-exp(waves/n));
  return sum;
}
