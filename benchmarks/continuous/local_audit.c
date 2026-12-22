/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GNU ld --wrap=real_value probe for complete 100000-call trials only. */
#include <stdio.h>
#include <stdlib.h>
#include "tasks.h"

static unsigned long count;

static void verify_count(void)
{
  if (count != 100000) {
    fprintf(stderr, "Expected 100000 objective calls, observed %lu\n", count);
    abort();
  }
}

double __real_real_value(const real_task *, const double *, int);

double __wrap_real_value(const real_task *task, const double *x, int n)
{
  if (!count && atexit(verify_count)) abort();
  ++count;
  return __real_real_value(task, x, n);
}
