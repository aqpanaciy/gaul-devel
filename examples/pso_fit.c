/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Fit y = slope*x + intercept by maximising the negative squared error. */
#include <gaul.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
  const double (*samples)[2];
  size_t count;
  uint64_t pause_at;
} fit_data;

static double score(const double *p, size_t dimensions, void *userdata)
{
  const fit_data *data = userdata;
  double error = 0;
  size_t i;
  (void)dimensions;
  for (i = 0; i < data->count; ++i) {
    double residual = p[0]*data->samples[i][0] + p[1] - data->samples[i][1];
    error += residual*residual;
  }
  return -error;
}

static int progress(const ga_pso_result *result, void *userdata)
{
  const fit_data *data = userdata;
  return result->evaluations != data->pause_at;
}

int main(void)
{
  const double samples[][2] = {{-2, -5}, {-1, -3}, {0, -1}, {1, 1}, {2, 3}};
  fit_data data = {samples, sizeof(samples)/sizeof(samples[0]), 27};
  const double lower[] = {0, -4}, upper[] = {5, 4};
  const uint64_t budget = 20000;
  double best[2];
  ga_pso_options opt;
  ga_pso_context *swarm = NULL;
  ga_pso_result result;
  ga_pso_status status = ga_pso_defaults(&opt, GA_PSO_SELECTED);
  if (status != GA_PSO_OK) goto failed;
  opt.generator = GA_PSO_MT19937;
  opt.seed = 42;
  opt.direction = GA_PSO_MAXIMIZE;
  opt.boundary = GA_PSO_REFLECT;
  opt.restart = GA_PSO_PARTIAL;
  opt.use_target = 1;
  opt.target = -1e-12;
  opt.progress = progress;

  status = ga_pso_create(&swarm, 2, lower, upper, score, &data, &opt);
  if (status != GA_PSO_OK) goto failed;
  status = ga_pso_run(swarm, budget);
  if (status == GA_PSO_CANCELLED) {
    /* Finish the interrupted sweep, then request only the unused budget. */
    status = ga_pso_get_result(swarm, &result, best, 2);
    if (status != GA_PSO_OK) goto failed;
    printf("paused=%llu score=%.17g\n",
           (unsigned long long)result.evaluations, result.best_value);
    status = ga_pso_step(swarm);
    if (status == GA_PSO_OK) {
      status = ga_pso_get_result(swarm, &result, best, 2);
      if (status != GA_PSO_OK) goto failed;
      status = ga_pso_run(swarm, budget-result.evaluations);
    }
  }
  if (status != GA_PSO_TARGET && status != GA_PSO_OK) goto failed;
  status = ga_pso_get_result(swarm, &result, best, 2);
  if (status != GA_PSO_OK) goto failed;
  printf("slope=%.17g intercept=%.17g score=%.17g evaluations=%llu first_hit=%llu restarts=%llu\n",
         best[0], best[1], result.best_value, (unsigned long long)result.evaluations,
         (unsigned long long)result.first_hit, (unsigned long long)result.restarts);
  ga_pso_destroy(swarm);
  return EXIT_SUCCESS;

failed:
  fprintf(stderr, "Line fit failed (status %d)\n", (int)status);
  ga_pso_destroy(swarm);
  return EXIT_FAILURE;
}
