#include <gaul.h>
#include <iostream>

int main()
{
  GAreplace replacements[] = {ga_replace_worst, ga_replace_random};
  if (replacements[0] == replacements[1]) return 1;
  population empty = {};
  empty.num_chromosomes = empty.len_chromosomes = 1;
  ga_convergence_rule rule = {GA_ALLELE_INTEGER, 1, 0, 0, NULL, NULL};
  ga_convergence stats;
  if (!ga_population_convergence(&empty, &rule, 1, &stats) ||
      stats.genotypes.comparisons != 0) return 1;
  ga_fitness_history history;
  if (!ga_fitness_history_reset(&history, GA_STATS_MAXIMIZE) ||
      !ga_fitness_history_record(&history, 1, 4) ||
      !ga_fitness_history_record(&history, 1, 2) ||
      history.samples != 2 || history.online != 3 || history.offline != 4) return 1;
  ga_pso_options swarm;
  if (ga_pso_defaults(&swarm, GA_PSO_SELECTED) != GA_PSO_OK ||
      swarm.particles != 20 || swarm.direction != GA_PSO_MINIMIZE) return 1;
  const int weights[] = {0, 3, 5, 3, 0, 4, 5, 4, 0};
  int tour[3];
  ga_aco_tsp_options options;
  ga_aco_tsp_result result;
  ga_aco_tsp_defaults(&options);
  options.attempts = 7;
  if (ga_aco_tsp(3, weights, 9, &options, tour, 3, &result) != GA_ACO_OK ||
      result.cost != 12 || result.feasible != 7) return 1;
  gaulbyte data[16] = {};
  ga_bit_encode_gray_real(data, 0, 64, 64, -0.375);
  boolean valid = ga_bit_decode_gray_real(data, 0, 64, 64) == -0.375;
  std::cout << "GAUL " << ga_get_major_version() << std::endl;
  return valid && ga_get_major_version() == GA_MAJOR_VERSION ? 0 : 1;
}
