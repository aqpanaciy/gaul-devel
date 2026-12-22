/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Compare standalone and hybrid refinement from the same scored leader. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>

static double sphere(const double *x, size_t n, void *data)
{
  size_t i;
  double loss = 0;
  ++*(unsigned *)data;
  for (i = 0; i < n; ++i) loss += x[i]*x[i];
  return loss;
}

int main(void)
{
  const double lo[] = {-5, -2}, hi[] = {5, 2};
  ga_pso_context *swarm = NULL;
  ga_local_context *local = NULL;
  ga_pso_result initial, direct, refined;
  double point[2], other[2];
  unsigned calls = 0, separate = 0;
  int rc = EXIT_FAILURE;
  if (ga_pso_create(&swarm, 2, lo, hi, sphere, &calls, NULL) != GA_PSO_OK ||
      ga_pso_step(swarm) != GA_PSO_OK ||
      ga_pso_get_result(swarm, &initial, point, 2) != GA_PSO_OK) goto done;

  /* Standalone search must evaluate the starting point itself. */
  if (ga_local_create(&local, 2, lo, hi, point, GA_LOCAL_HILL, 0.1,
                      sphere, &separate, NULL) != GA_PSO_OK ||
      ga_local_run(local, 1001) != GA_PSO_OK ||
      ga_local_get_result(local, &direct, other, 2) != GA_PSO_OK) goto done;

  /* The second block continues from exactly where the first stopped. */
  if (ga_pso_refine(swarm, GA_LOCAL_HILL, 0.1, 37) != GA_PSO_OK ||
      ga_pso_refine(swarm, GA_LOCAL_HILL, 0.1, 963) != GA_PSO_OK ||
      ga_pso_get_result(swarm, &refined, point, 2) != GA_PSO_OK) goto done;
  if (direct.best_value != refined.best_value || other[0] != point[0] ||
      other[1] != point[1] || calls != refined.evaluations ||
      separate != 1001 || refined.evaluations != initial.evaluations+1000) goto done;
  printf("initial=%.17g refined=%.17g evaluations=%u sweeps=%llu\n",
         initial.best_value, refined.best_value, calls, (unsigned long long)refined.sweeps);
  rc = EXIT_SUCCESS;
done:
  ga_local_destroy(local);
  ga_pso_destroy(swarm);
  return rc;
}
