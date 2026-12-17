/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Minimise the sum of squares with the default Classic swarm. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>

static double sphere(const double *x, size_t dimensions, void *userdata)
{
  double sum = 0;
  size_t i;
  (void)userdata;
  for (i = 0; i < dimensions; ++i) sum += x[i]*x[i];
  return sum;
}

int main(void)
{
  const double lower[] = {-5, -2}, upper[] = {5, 2};
  ga_pso_context *swarm = NULL;
  ga_pso_result result;
  double best[2];

  /* NULL options select Classic, minimisation and the built-in stream. */
  ga_pso_status status = ga_pso_create(&swarm, 2, lower, upper, sphere, NULL, NULL);
  if (status == GA_PSO_OK) status = ga_pso_run(swarm, 10000);
  if (status == GA_PSO_OK) status = ga_pso_get_result(swarm, &result, best, 2);
  ga_pso_destroy(swarm);
  if (status != GA_PSO_OK) {
    fprintf(stderr, "Sphere search failed (status %d)\n", (int)status);
    return EXIT_FAILURE;
  }

  /* Both outputs are caller-owned copies. */
  printf("x=%.17g y=%.17g loss=%.17g evaluations=%llu\n",
         best[0], best[1], result.best_value, (unsigned long long)result.evaluations);
  return EXIT_SUCCESS;
}
