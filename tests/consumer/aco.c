/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "ACO line %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
  const int graph[] = {
    0,5,41,36,18,22,37,30,28,40,
    5,0,44,3,23,19,37,25,29,30,
    41,44,0,23,37,20,37,18,16,28,
    36,3,23,0,12,8,34,3,17,20,
    18,23,37,12,0,19,9,19,30,48,
    22,19,20,8,19,0,39,46,38,27,
    37,37,37,34,9,39,0,6,23,13,
    30,25,18,3,19,46,6,0,27,33,
    28,29,16,17,30,38,23,27,0,18,
    40,30,28,20,48,27,13,33,18,0
  };
  const int expected[] = {9,6,7,3,1,0,4,5,2,8};
  int triangle[] = {0,INT_MAX,INT_MAX, INT_MAX,0,INT_MAX, INT_MAX,INT_MAX,0};
  int square[] = {0,1,-1,1, 1,0,1,-1, -1,1,0,1, 1,-1,1,0};
  int tour[10], replay[10], seen[10] = {0}, i;
  uint64_t sum = 0;
  ga_aco_tsp_options options;
  ga_aco_tsp_result r, s;

  random_init();
  ga_aco_tsp_defaults(&options);
  CHECK(options.seed == 0 && options.attempts == 2048 && options.ants == 8);
  CHECK(options.evaporation == 0.25 && !options.two_opt_tours && !options.two_opt_probes);
  options.attempts = 128;
  CHECK(ga_aco_tsp(10, graph, 100, &options, tour, 10, &r) == GA_ACO_OK);
  CHECK(r.attempts == 128 && r.feasible == 128 && r.best_attempt == 72 && r.cost == 121);
  CHECK(!memcmp(tour, expected, sizeof tour) && !r.probes && !r.moves);
  CHECK(random_rand() == 2697212993u);

  options.attempts = 13;
  options.seed = UINT32_MAX;
  options.two_opt_tours = 5;
  options.two_opt_probes = 32;
  CHECK(ga_aco_tsp(10, graph, 100, &options, tour, 10, &r) == GA_ACO_OK);
  CHECK(r.attempts == 13 && r.feasible == 13 && r.probes == 160 && r.moves && r.moves <= 160);
  for (i = 0; i < 10; ++i) {
    CHECK(tour[i] >= 0 && tour[i] < 10 && !seen[tour[i]]);
    seen[tour[i]] = 1;
  }
  for (i = 0; i < 10; ++i) sum += graph[tour[i]*10 + tour[(i+1)%10]];
  CHECK(r.cost == sum && sum >= 121);
  CHECK(ga_aco_tsp(4, square, 16, &options, replay, 10, &s) == GA_ACO_OK);
  CHECK(s.cost == 4 && !s.moves && s.probes == 160);
  CHECK(ga_aco_tsp(10, graph, 100, &options, replay, 10, &s) == GA_ACO_OK);
  CHECK(!memcmp(tour, replay, sizeof tour) && s.moves == r.moves && s.cost == r.cost);
  CHECK(s.best_attempt == r.best_attempt && s.probes == r.probes);

  square[1] = square[4] = -1;
  replay[0] = -42;
  CHECK(ga_aco_tsp(4, square, 16, &options, replay, 10, &s) == GA_ACO_NO_TOUR);
  CHECK(!s.feasible && !s.best_attempt && !s.cost && !s.probes && !s.moves);
  CHECK(s.attempts == 13 && replay[0] == -42);
  CHECK(ga_aco_tsp(3, triangle, 9, &options, replay, 10, &s) == GA_ACO_INVALID);
  options.two_opt_tours = 0;
  CHECK(ga_aco_tsp(4, square, 16, &options, replay, 10, &s) == GA_ACO_INVALID);
  options.two_opt_probes = 0;
  options.ants = 0;
  CHECK(ga_aco_tsp(4, square, 16, &options, replay, 10, &s) == GA_ACO_INVALID);
  options.ants = 8;
  options.attempts = 0;
  CHECK(ga_aco_tsp(4, square, 16, &options, replay, 10, &s) == GA_ACO_INVALID);
  options.attempts = 1;
  options.evaporation = NAN;
  CHECK(ga_aco_tsp(4, square, 16, &options, replay, 10, &s) == GA_ACO_INVALID);
  CHECK(ga_aco_tsp(4, square, 15, NULL, replay, 10, &s) == GA_ACO_INVALID);
  CHECK(ga_aco_tsp(4, square, 16, NULL, replay, 3, &s) == GA_ACO_INVALID);
  CHECK(ga_aco_tsp(INT_MAX, square, SIZE_MAX, NULL, replay, SIZE_MAX, &s) == GA_ACO_INVALID);
  CHECK(ga_aco_tsp(4, NULL, 16, NULL, replay, 10, &s) == GA_ACO_INVALID);
  CHECK(ga_aco_tsp(4, square, 16, NULL, NULL, 10, &s) == GA_ACO_INVALID);
  CHECK(ga_aco_tsp(4, square, 16, NULL, replay, 10, NULL) == GA_ACO_INVALID);
  square[1] = 1;
  CHECK(ga_aco_tsp(4, square, 16, NULL, replay, 10, &s) == GA_ACO_INVALID);
  square[1] = square[4] = -2;
  CHECK(ga_aco_tsp(4, square, 16, NULL, replay, 10, &s) == GA_ACO_INVALID);
  CHECK(s.attempts == 13 && replay[0] == -42);

  options.evaporation = 1;
  CHECK(ga_aco_tsp(3, triangle, 9, &options, tour, 3, &s) == GA_ACO_OK);
  CHECK(s.cost == (uint64_t)INT_MAX * 3 && s.best_attempt == 1 && s.feasible == 1);
  memset(triangle, 0, sizeof triangle);
  CHECK(ga_aco_tsp(3, triangle, 9, NULL, tour, 3, &s) == GA_ACO_OK);
  CHECK(s.cost == 0 && s.best_attempt == 1 && s.feasible == 2048);
  return 0;
}
