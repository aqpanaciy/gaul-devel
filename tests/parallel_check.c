/* Score a known population. Every integer 1..16 must survive exactly once. */
#include "gaul.h"
#include <stdatomic.h>

enum { count = 16 };
static int workers;
static atomic_int hits[count];
static pid_t parent;
#ifdef HAVE_PTHREADS
static pthread_barrier_t ready;
#endif

static boolean evaluate(population *pop, entity *item)
{
  int id = ((char *)item->chromosome[0])[0];
  (void)pop;
  if (id < 1 || id > count) return FALSE;
  if (parent) {
    if (getpid() == parent) return FALSE;
  } else {
    atomic_fetch_add(&hits[id-1], 1);
#ifdef HAVE_PTHREADS
    /* A serial fallback cannot pass the two-worker test. */
    pthread_barrier_wait(&ready);
#elif defined(USE_OPENMP)
    if (omp_get_num_threads() != workers) return FALSE;
#endif
  }
  item->fitness = id * id;
  return TRUE;
}

int main(int argc, char **argv)
{
  int i, pass;
  population *pop;
  if (argc != 3) return 2;
  workers = atoi(argv[2]);
  if (workers != 1 && workers != 2) return 2;
  if (!strcmp(argv[1], "fork")) parent = getpid();
#ifdef HAVE_PTHREADS
  if (pthread_barrier_init(&ready, NULL, workers)) return 1;
#elif defined(USE_OPENMP)
  ga_init_openmp();
  omp_set_dynamic(0);
  omp_set_num_threads(workers);
#endif
  random_seed(42);
  for (pass = 0; pass < 3; pass++) {
    pop = ga_genesis_char(count, 1, 1, NULL, NULL, NULL, NULL,
        evaluate, ga_seed_printable_random, NULL, ga_select_one_sus,
        ga_select_two_sus, ga_mutate_printable_singlepoint_drift,
        ga_crossover_char_allele_mixing, NULL, NULL);
    ga_population_set_parameters(pop, GA_SCHEME_DARWIN,
        GA_ELITISM_PARENTS_SURVIVE, 0.0, 0.0, 0.0);
    ga_population_seed(pop);
    for (i = 0; i < count; i++)
      ((char *)pop->entity_iarray[i]->chromosome[0])[0] = i + 1;
    /* Zero generations isolates initial evaluation and ranking. */
    if (parent) ga_evolution_forked(pop, 0);
#ifdef HAVE_PTHREADS
    else ga_evolution_threaded(pop, 0);
#else
    else ga_evolution(pop, 0);
#endif
    if (pop->size != count) return 1;
    for (i = 0; i < count; i++) {
      entity *item = ga_get_entity_from_rank(pop, i);
      if (!parent && atomic_exchange(&hits[i], 0) != 1) return 1;
      if (((char *)item->chromosome[0])[0] != count - i ||
          item->fitness != (count - i) * (count - i)) return 1;
    }
    printf("%s workers=%d scored=%d best=%.0f\n", argv[1], workers,
           count, pop->entity_iarray[0]->fitness);
    ga_extinction(pop);
  }
#ifdef HAVE_PTHREADS
  pthread_barrier_destroy(&ready);
#endif
  return 0;
}
