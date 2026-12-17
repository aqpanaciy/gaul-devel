#include "study.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A full generation with a known parent prefix and four tagged children.
 * The custom best-set case exceeds a typical pipe or eager message. */
static const double scores[] = {9, 7, 3, 10, 9, 8, 2};
static int node, distributed, nodes = 1;
static int failures, sentinels, hooks;
static int comparisons[128], length, calls[7];

static void check(int ok, int line)
{
    if (ok) return;
    fprintf(stderr, "evolution check failed on rank %d at line %d\n", node, line);
#ifdef HAVE_MPI
    if (distributed) MPI_Abort(MPI_COMM_WORLD, 1);
#endif
    exit(1);
}
#define CHECK(x) check(!!(x), __LINE__)

static int tag(entity *e)
{
    int id = ((int *)e->chromosome[0])[0];
    CHECK(id >= 0 && id < 7);
    return id;
}

static boolean evaluate(population *p, entity *e)
{
    int i, t = tag(e);
    ++calls[t];
    e->fitness = scores[t] + (e->fitness == GA_MIN_FITNESS ? 0 : 100);
    for (i = 0; i < p->fitness_dimensions; ++i)
        e->fitvector[i] = i == 0 ? t : i == 1 ? 6 - t : i;
    if (sentinels & (1 << t)) e->fitness = GA_MIN_FITNESS;
    return !(failures & (1 << t));
}

static boolean count_hook(int generation, population *p)
{
    CHECK(p->size > 0 && generation == hooks);
    ++hooks;
    return TRUE;
}

static boolean select_parent(population *p, entity **parent)
{
    if (p->select_state == 4) return TRUE;
    ++p->select_state;
    *parent = p->entity_iarray[0];
    return FALSE;
}

static void mutate(population *p, entity *parent, entity *child)
{
    (void)parent;
    ((int *)child->chromosome[0])[0] = 2 + p->select_state;
}

static int compare(population *a, entity *x, population *b, entity *y)
{
    CHECK(x->fitness > GA_MIN_FITNESS && y->fitness > GA_MIN_FITNESS);
    CHECK(a == b && length < 128);
    comparisons[length++] = 10 * tag(x) + tag(y);
    return (x->fitness > y->fitness) - (x->fitness < y->fitness);
}

static population *make_pool(ga_elitism_type mode, int dimensions, int custom)
{
    int i;
    population *p = ga_population_new(3, 1, 1);
    p->chromosome_constructor = ga_chromosome_integer_allocate;
    p->chromosome_replicate = ga_chromosome_integer_replicate;
    p->chromosome_destructor = ga_chromosome_integer_deallocate;
    p->chromosome_to_bytes = ga_chromosome_integer_to_bytes;
    p->chromosome_from_bytes = ga_chromosome_integer_from_bytes;
    p->select_one = select_parent;
    p->select_two = ga_select_two_bestof2;
    p->mutate = mutate;
    p->crossover = ga_crossover_integer_singlepoints;
    p->evaluate = evaluate;
    if (custom) p->rank = compare;
    ga_population_set_parameters(p, GA_SCHEME_DARWIN, mode, 0, 1, 0);
    ga_population_set_fitness_dimensions(p, dimensions);
    if (!node)
        for (i = 0; i < 3; ++i) {
            entity *e = ga_get_free_entity(p);
            ((int *)e->chromosome[0])[0] = i;
        }
    memset(calls, 0, sizeof calls);
    length = 0;
    return p;
}

static void run_generations(population *p, enum backend backend, int limit, int expected)
{
    switch (backend) {
    case SERIAL: CHECK(ga_evolution(p, limit) == expected); break;
#ifdef HAVE_PTHREADS
    case THREADED: CHECK(ga_evolution_threaded(p, limit) == expected); break;
#endif
#if !defined(W32_CRIPPLED) && !defined(GAUL_NO_FORK)
    case FORKED: CHECK(ga_evolution_forked(p, limit) == expected); break;
#endif
#ifdef HAVE_MPI
    case COLLECTIVE_MP: CHECK(ga_evolution_mp(p, limit) == expected); break;
    case ATTACHED_MPI:
        if (node) ga_attach_mpi_slave(p);
        else {
            CHECK(ga_evolution_mpi(p, limit) == expected);
            ga_detach_mpi_slaves();
        }
        break;
#endif
    default: CHECK(0);
    }
}

static void verify_result(population *p, const char *order, int *ids, int capture)
{
    int i, j;
    CHECK(p->size == (int)strlen(order));
    for (i = 0; i < p->size; ++i) {
        entity *e = p->entity_iarray[i];
        int id = ga_get_entity_id_from_rank(p, i), t = tag(e);
        CHECK(t == order[i] - '0' && p->entity_array[id] == e);
        if (capture) ids[i] = id;
        else if (!node) CHECK(ids[i] == id);
        CHECK(e->fitness == scores[t] +
              (p->elitism == GA_ELITISM_RESCORE_PARENTS && t < 3 ? 100 : 0));
        for (j = 0; j < p->fitness_dimensions; ++j)
            CHECK(e->fitvector[j] == (j == 0 ? t : j == 1 ? 6 - t : j));
    }
}

/* Failure masks use one bit per tag. A failed evaluator has already
 * written a plausible score and vector, neither of which may survive. */
static void check_boundaries(enum backend backend)
{
    static const struct {
        ga_elitism_type mode;
        int target, fail, sentinel, offspring, limit, completed, hook_count;
        const char *order;
    } cases[] = {
        {GA_ELITISM_PARENTS_SURVIVE, 0, 0, 0, 0, 2, 0, 0, ""},
        {GA_ELITISM_PARENTS_SURVIVE, 3, 5, 2, 1, 2, 0, 0, ""},
        {GA_ELITISM_PARENTS_SURVIVE, 3, 1, 2, 0, 2, 2, 3, "2"},
        {GA_ELITISM_ONE_PARENT_SURVIVES, 1, 0, 0, 0, 2, 2, 3, "0"},
        {GA_ELITISM_PARENTS_DIE, 3, 0, 0, 0, 2, 1, 1, ""},
        {GA_ELITISM_PARENTS_DIE, 3, 40, 80, 1, 2, 1, 1, ""},
        {GA_ELITISM_PARENTS_DIE, 3, 40, 64, 1, 1, 1, 2, "4"},
        {GA_ELITISM_BEST_SET_SURVIVE, 3, 8, 64, 1, 1, 1, 2, "045"},
        {GA_ELITISM_PARETO_SET_SURVIVE, 3, 8, 64, 1, 1, 1, 2, "04512"}
    };
    size_t i;
    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        int ids[7];
        population *p = make_pool(cases[i].mode, 2, 1);
        p->stable_size = cases[i].target;
        if (!node) ga_genocide(p, p->stable_size);
        p->generation_hook = count_hook;
        p->mutation_ratio = cases[i].offspring;
        failures = cases[i].fail;
        sentinels = cases[i].sentinel;
        hooks = 0;
        run_generations(p, backend, cases[i].limit, cases[i].completed);
        if (!node) CHECK(hooks == cases[i].hook_count);
        if (!node || backend == COLLECTIVE_MP)
            verify_result(p, cases[i].order, ids, 1);
        ga_extinction(p);
    }
    failures = sentinels = 0;
}

static void unexpected_replacement(population *p, entity *child)
{
    (void)p;
    (void)child;
    CHECK(0);
}

static void check_steady_state(void)
{
    population *p = make_pool(GA_ELITISM_PARENTS_SURVIVE, 0, 0);
    p->replace = unexpected_replacement;
    p->generation_hook = count_hook;
    hooks = 0;
    ga_genocide(p, 1);
    p->stable_size = 1;
    sentinels = 1 << 3;
    CHECK(!ga_evolution_steady_state(p, 1));
    CHECK(hooks == 2 && p->size == 1 && tag(p->entity_iarray[0]) == 0);
    sentinels = 0;
    hooks = 0;
    p->entity_iarray[0]->fitness = GA_MIN_FITNESS;
    failures = 1;
    CHECK(ga_evolution_steady_state(p, 1));
    CHECK(!hooks && !p->size);
    failures = 0;
    ga_extinction(p);
}

/* With one populated island, only its predecessor receives immigrants.
 * Other empty ranks must still participate in the MPI exchange. */
enum island_setup { ALL_POPULATED, ALL_EMPTY, ONE_POPULATED };

static void check_migration(enum backend backend, enum island_setup setup)
{
    int i, ids[7], count = backend == COLLECTIVE_MP ? 1 : 2;
    population *islands[2];
    int expected = setup == ALL_EMPTY ? 0 : 1;
    random_seed(42);
    for (i = 0; i < count; ++i) {
        population *p = make_pool(GA_ELITISM_PARETO_SET_SURVIVE, 2, 0);
        while (p->size < 3) {
            int t = p->size;
            entity *e = ga_get_free_entity(p);
            ((int *)e->chromosome[0])[0] = t;
        }
        p->mutation_ratio = 0;
        p->migration_ratio = 1;
        if (setup == ALL_EMPTY || (setup == ONE_POPULATED && (i || node))) {
            ga_genocide(p, 0);
            p->stable_size = 0;
        }
        islands[i] = p;
    }
    switch (backend) {
    case SERIAL: CHECK(ga_evolution_archipelago(count, islands, 1) == expected); break;
#ifdef HAVE_PTHREADS
    case THREADED: CHECK(ga_evolution_archipelago_threaded(count, islands, 1) == expected); break;
#endif
#ifdef HAVE_MPI
    case COLLECTIVE_MP: CHECK(ga_evolution_archipelago_mp(count, islands, 1) == expected); break;
    case ATTACHED_MPI:
        if (node) ga_attach_mpi_slave(islands[0]);
        else {
            CHECK(ga_evolution_archipelago_mpi(count, islands, 1) == expected);
            ga_detach_mpi_slaves();
        }
        break;
#endif
    default: CHECK(0);
    }
    for (i = 0; i < count; ++i) {
        const char *order = setup == ALL_POPULATED ? "001122" : "";
        if (setup == ONE_POPULATED && (!node || node == nodes - 1))
            order = "012";
        if (!node || backend == COLLECTIVE_MP)
            verify_result(islands[i], order, ids, 1);
        ga_extinction(islands[i]);
    }
}

int evolution_check(enum backend backend, int argc, char **argv)
{
    static const char *orders[] = {"", "304", "304", "345", "012", "306", "3045126"};
    int mode, custom;
    distributed = backend == COLLECTIVE_MP || backend == ATTACHED_MPI;
#ifdef HAVE_MPI
    if (distributed) {
        MPI_Init(&argc, &argv);
        MPI_Comm_rank(MPI_COMM_WORLD, &node);
        MPI_Comm_size(MPI_COMM_WORLD, &nodes);
        CHECK(nodes >= 2);
    }
#else
    (void)argc;
    (void)argv;
#endif
    for (mode = 1; mode <= 6; ++mode) {
        for (custom = 0; custom <= 1; ++custom) {
            int ids[7], reference[128], n = 0, i;
            int dimensions = mode == GA_ELITISM_BEST_SET_SURVIVE && custom ? 16384 : 2;
            population *p;
            if (!node) {
                p = make_pool((ga_elitism_type)mode, dimensions, custom);
                run_generations(p, SERIAL, 1, 1);
                verify_result(p, orders[mode], ids, 1);
                n = length;
                CHECK(!custom || n > 0);
                memcpy(reference, comparisons, n * sizeof(int));
                ga_extinction(p);
            }
            p = make_pool((ga_elitism_type)mode, dimensions, custom);
            run_generations(p, backend, 1, 1);
            if (!node || backend == COLLECTIVE_MP)
                verify_result(p, orders[mode], ids, 0);
            if (!node) CHECK(length == n && !memcmp(reference, comparisons, n * sizeof(int)));
            if (backend != FORKED) {
                int totals[7];
#ifdef HAVE_MPI
                if (distributed) {
                    if (!node)
                        for (i = 0; i < 7; ++i)
                            CHECK(calls[i] == (mode == GA_ELITISM_RESCORE_PARENTS && i < 3));
                    MPI_Allreduce(calls, totals, 7, MPI_INT, MPI_SUM, MPI_COMM_WORLD);
                } else
#endif
                    memcpy(totals, calls, sizeof totals);
                for (i = 0; i < 7; ++i)
                    CHECK(totals[i] == 1 + (mode == GA_ELITISM_RESCORE_PARENTS && i < 3));
            }
            ga_extinction(p);
        }
    }
    check_boundaries(backend);
    if (backend == SERIAL) check_steady_state();
    if (backend != FORKED) {
        check_migration(backend, ALL_POPULATED);
        check_migration(backend, ALL_EMPTY);
        check_migration(backend, ONE_POPULATED);
    }
#ifdef HAVE_MPI
    if (distributed) MPI_Finalize();
#endif
    if (!node) puts("All six modes agree with serial evolution for both rankers.");
    return 0;
}
