/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "tasks.h"
#include "../multi/zdt.h"
#include <math.h>
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", \
    __FILE__, __LINE__, #test); return 1; } } while (0)

static int close_value(double actual, double expected)
{
  return fabs(actual-expected) <= 1e-12*(1+fabs(expected));
}

int main(void)
{
  const char *names[] = {"sphere", "rosenbrock", "rastrigin", "ackley"};
  const int sizes[] = {2, 5, 10, 20};
  const double edges[] = {52.4288, 90036, 57.84942745157179, 21.57031115128249};
  const double fixtures[][3] = {{1,-2,5}, {1,0,100}, {0.5,0,20.25}, {1,1,3.625384938440364}};
  int i, j, k;
  real_task t;
  double x[20];
  double z[ZDT_DIM] = {0.25};
  CHECK(close_value(zdt_second(1, z), 0.5));
  CHECK(close_value(zdt_second(2, z), 0.9375));
  CHECK(close_value(zdt_second(3, z), 0.25));
  z[0] = 0;
  for (i = 1; i <= 3; ++i) CHECK(zdt_second(i, z) == 1);
  for (i = 1; i < ZDT_DIM; ++i) z[i] = 1;
  for (i = 1; i <= 3; ++i) CHECK(zdt_second(i, z) == 10);
  z[0] = 0.25;
  CHECK(close_value(zdt_second(3, z), 10*(1-sqrt(0.025))-0.25));
  CHECK(!real_init(&t, "unknown", 2));
  for (i = 0; i < 4; ++i) {
    CHECK(!real_init(&t, names[i], 3));
    for (j = 0; j < 4; ++j) {
      CHECK(real_init(&t, names[i], sizes[j]));
      for (k = 0; k < t.n; ++k) x[k] = i == 1 ? 1 : 0;
      CHECK(close_value(real_value(&t, x, t.n), 0));
      CHECK(isnan(real_value(&t, x, t.n-1)));
    }
    CHECK(real_init(&t, names[i], 2));
    CHECK(close_value(real_value(&t, fixtures[i], 2), fixtures[i][2]));
    x[0] = x[1] = t.lo;
    CHECK(close_value(real_value(&t, x, 2), edges[i]));
    x[0] = x[1] = t.hi;
    CHECK(close_value(real_value(&t, x, 2), i == 1 ? 810081 : edges[i]));
    x[0] = t.lo-1000;
    x[1] = t.hi+1000;
    CHECK(isnan(real_value(&t, x, 2)));
    CHECK(real_clip(&t, x) == 2 && x[0] == t.lo && x[1] == t.hi);
    CHECK(real_clip(&t, x) == 0 && isfinite(real_value(&t, x, 2)));
    x[0] = INFINITY;
    CHECK(real_clip(&t, x) < 0 && isnan(real_value(&t, x, 2)));
    x[0] = NAN;
    CHECK(real_clip(&t, x) < 0 && isnan(real_value(&t, x, 2)));
  }
  return 0;
}
