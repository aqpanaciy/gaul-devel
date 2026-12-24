#include <gaul.h>
#include <iostream>
#include <cstdio>
#include <cstring>
#include <string>

static void *copy_text(const void *src, void *)
{
  return new std::string(*static_cast<const std::string *>(src));
}

static void release_text(void *value, void *)
{
  delete static_cast<std::string *>(value);
}

static uint32_t encode_text(const void *value, gaulbyte *dst, uint32_t capacity, void *)
{
  const std::string &text = *static_cast<const std::string *>(value);
  if (text.empty() || text.size() > 64) return 0;
  if (dst) {
    if (text.size() > capacity) return 0;
    std::memcpy(dst, text.data(), text.size());
  }
  return static_cast<uint32_t>(text.size());
}

static void *decode_text(const gaulbyte *src, uint32_t size, void *)
{
  return new std::string(reinterpret_cast<const char *>(src), size);
}

static bool check_trees()
{
  ga_tree_limit limit = {2, 1};
  ga_tree_config cfg = {{copy_text, release_text, encode_text, decode_text, NULL, 42, 64}, &limit, NULL};
  population *pop = ga_tree_population_new(2, 1, &cfg);
  if (!pop) return false;
  std::string first("a\0b", 3), second("right child");
  ga_tree_node nodes[] = {{&first, -1, 1}, {&second, -1, -1}};
  entity *item = ga_get_free_entity(pop);
  const char *path = "tree-strings.dat";
  bool ok = ga_tree_set(pop, item, 0, nodes, 2) && ga_tree_entity_write(pop, item, path);
  entity *copy = ok ? ga_tree_entity_read(pop, path) : NULL;
  if (ok) std::remove(path);
  int n;
  const ga_tree_node *out = ga_tree_nodes(pop, copy, 0, &n);
  ok = out && n == 2 && out[0].left == -1 && out[0].right == 1 &&
       *static_cast<const std::string *>(out[0].value) == first &&
       *static_cast<const std::string *>(out[1].value) == second;
  ga_extinction(pop);
  return ok;
}

static bool check_lists()
{
  ga_list_config cfg = {copy_text, release_text, encode_text, decode_text, NULL, 42, 64};
  population *pop = ga_list_population_new(2, 1, 2, &cfg);
  if (!pop) return false;
  const char *path = "list-strings.dat";
  entity *item = ga_get_free_entity(pop);
  std::string first("a\0b", 3), second("longer value");
  bool ok = ga_list_insert(pop, item, 0, 0, &first) &&
            ga_list_insert(pop, item, 0, 1, &second) && ga_list_entity_write(pop, item, path);
  entity *copy = ok ? ga_list_entity_read(pop, path) : NULL;
  if (ok) std::remove(path);
  if (copy) {
    DLList *head = static_cast<DLList *>(copy->chromosome[0]);
    ok = head && head->next && !head->next->next &&
         *static_cast<std::string *>(head->data) == first &&
         *static_cast<std::string *>(head->next->data) == second;
  } else ok = false;
  ga_extinction(pop);
  return ok;
}

int main()
{
  ga_list_config missing = {};
  if (ga_list_population_new(2, 1, 4, &missing) || !check_lists() || !check_trees()) return 1;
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
