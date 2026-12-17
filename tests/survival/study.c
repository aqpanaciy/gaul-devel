#include "study.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(W32_CRIPPLED) && !defined(GAUL_NO_FORK)
#include <unistd.h>
static int report_fd = -1;
#endif

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #test); exit(1); \
} } while (0)

static const double scores[] = {9, 7, 3, 10, 9, 8, 2};
static int deaths[7], ids[7];
static int calls[7];
static int fail_tag = -1;
#ifdef USE_OPENMP
static int expected_threads;
#endif
static int trace[128], events;

static void record(int event)
{
    CHECK(events < 128);
    trace[events++] = event;
}

static int tag(entity *e)
{
    int i = ((int *)e->chromosome[0])[0];
    CHECK(i >= 0 && i < 7);
    return i;
}

static void destroy(population *p, entity *e)
{
    record(-1 - tag(e));
    CHECK(++deaths[tag(e)] == 1);
    ga_chromosome_integer_deallocate(p, e);
}

static boolean rescore(population *p, entity *e)
{
    int i = tag(e);
    (void)p;
#ifdef USE_OPENMP
    if (expected_threads) CHECK(omp_get_num_threads() == expected_threads);
#endif
    ++calls[i];
#if !defined(W32_CRIPPLED) && !defined(GAUL_NO_FORK)
    /* A child has a private copy of calls. Report the actual invocation. */
    if (report_fd >= 0) CHECK(write(report_fd, &i, sizeof i) == sizeof i);
#endif
    if (i == fail_tag) return FALSE;
    e->fitness += 100;
    return TRUE;
}

static population *fixture(ga_elitism_type mode, int count)
{
    int i;
    population *p = ga_population_new(mode == GA_ELITISM_RESCORE_PARENTS ? 7 : 3, 1, 1);
    p->chromosome_constructor = ga_chromosome_integer_allocate;
    p->chromosome_replicate = ga_chromosome_integer_replicate;
    p->chromosome_destructor = destroy;
    p->evaluate = rescore;
    p->elitism = mode;
    if (mode == GA_ELITISM_BEST_SET_SURVIVE || mode == GA_ELITISM_PARETO_SET_SURVIVE)
        ga_population_set_fitness_dimensions(p, 2);
    memset(deaths, 0, sizeof deaths);
    memset(calls, 0, sizeof calls);
    events = 0;
    for (i = 0; i < count; ++i) {
        entity *e = ga_get_free_entity(p);
        ((int *)e->chromosome[0])[0] = i;
        e->fitness = scores[i];
        if (p->fitness_dimensions) {
            e->fitvector[0] = i;
            e->fitvector[1] = 6 - i;
        }
        ids[i] = ga_get_entity_id_from_rank(p, i);
    }
    p->orig_size = 3;
    return p;
}

static void verify_live(population *p, int count, const char *order)
{
    int i;
    CHECK(p->size == (int)strlen(order));
    for (i = 0; i < p->size; ++i) {
        int wanted = order[i] - '0';
        CHECK(tag(p->entity_iarray[i]) == wanted);
        CHECK(p->entity_array[ids[wanted]] == p->entity_iarray[i]);
    }
    for (i = p->size; i < count; ++i) CHECK(!p->entity_iarray[i]);
    for (i = 0; i < count; ++i) {
        CHECK(deaths[i] == (strchr(order, '0' + i) == NULL));
        if (deaths[i]) CHECK(!p->entity_array[ids[i]]);
    }
}

static void verify(population *p, int count, const char *order)
{
    int i;
    verify_live(p, count, order);
    ga_extinction(p);
    for (i = 0; i < count; ++i) CHECK(deaths[i] == 1);
}

static void replacement(void)
{
    static const struct {
        double fitness;
        const char *order;
    } cases[] = {
        {10, "301"}, {8, "031"}, {7, "013"}, {3, "013"}, {2, "012"}
    };
    size_t i;
    population *p;
    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        int j;
        p = fixture(GA_ELITISM_PARENTS_SURVIVE, 4);
        p->entity_iarray[3]->fitness = cases[i].fitness;
        ga_replace_by_fitness(p, p->entity_iarray[3]);
        CHECK(p->orig_size == 3 && p->size == 3);
        for (j = 0; j < p->size; ++j) {
            int t = cases[i].order[j] - '0';
            CHECK(p->entity_iarray[j]->fitness == (t == 3 ? cases[i].fitness : scores[t]));
        }
        verify(p, 4, cases[i].order);
    }

    /* A pending child can be anywhere after the ranked parent prefix. */
    p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
    ga_replace_by_fitness(p, p->entity_array[ids[4]]);
    verify_live(p, 7, "041356");
    ga_replace_by_fitness(p, p->entity_array[ids[3]]);
    verify_live(p, 7, "30456");
    ga_replace_by_fitness(p, p->entity_array[ids[6]]);
    verify_live(p, 7, "3045");
    ga_replace_by_fitness(p, p->entity_array[ids[5]]);
    CHECK(p->orig_size == 3);
    verify(p, 7, "304");
}

static void legacy(enum backend backend, const char *name)
{
    int i, mode;
    for (mode = 1; mode <= 6; ++mode) {
        population *p = fixture((ga_elitism_type)mode, 7);
        const char *order = "304";
        if (mode == GA_ELITISM_ONE_PARENT_SURVIVES)
            p->entity_iarray[0]->fitness = 7.5;
        if (backend == SERIAL) CHECK(trial_survival(p, NULL, NULL));
        else study_native(p, backend);

        if (mode == GA_ELITISM_ONE_PARENT_SURVIVES || mode == GA_ELITISM_PARENTS_DIE)
            order = "345";
        if (mode == GA_ELITISM_BEST_SET_SURVIVE && backend == SERIAL)
            order = "306";
        if (mode == GA_ELITISM_PARETO_SET_SURVIVE && backend == SERIAL)
            order = "3045126";
        if (mode == GA_ELITISM_RESCORE_PARENTS) {
            order = "0123456";
            for (i = 0; i < 7; ++i)
                CHECK(p->entity_array[ids[i]]->fitness == scores[i] + (i < 3 ? 100 : 0));
        }
        printf("%s mode %d:", name, mode);
        for (i = 0; i < p->size; ++i) printf(" %d", tag(p->entity_iarray[i]));
        puts("");
        verify(p, 7, order);
    }

    /* With weak offspring only rank zero can compete. The earlier case
     * demonstrates that even this parent can lose to better offspring. */
    {
        population *p = fixture(GA_ELITISM_ONE_PARENT_SURVIVES, 7);
        for (i = 3; i < 7; ++i) p->entity_iarray[i]->fitness = 7 - i;
        study_native(p, backend);
        verify(p, 7, "034");
    }
}

enum strategy { BEST, CHILDREN, DUPLICATE, FOREIGN, INVALID, VACANT,
                SHORT_LIST, LONG_LIST, UNWRITTEN, DECLINE };
struct request {
    enum strategy strategy;
    struct key foreign;
    int calls;
};

static int choose(const struct candidate *v, int n, int k, struct key *out, void *ctx)
{
    struct request *r = ctx;
    int i, j, used[7] = {0};
    ++r->calls;
    CHECK(n == 7 && k == 3);
    for (i = 0; i < n; ++i) {
        CHECK(v[i].parent == (i < 3));
        CHECK(v[i].fitness == scores[i]);
    }
    if (r->strategy == UNWRITTEN) return k;
    for (i = 0; i < k; ++i) {
        int best = -1;
        for (j = 0; j < n; ++j) {
            if (used[j] || (r->strategy == CHILDREN && v[j].parent)) continue;
            if (best < 0 || v[j].fitness > v[best].fitness) best = j;
        }
        CHECK(best >= 0);
        used[best] = 1;
        out[k - i - 1] = v[best].key; /* Intentionally reverse nominations. */
    }
    switch (r->strategy) {
    case DUPLICATE: out[2] = out[0]; break;
    case FOREIGN: out[2] = r->foreign; break;
    case INVALID: out[2].id = 9999; break;
    case VACANT: out[2].id = 0; break;
    case SHORT_LIST: return k - 1;
    case LONG_LIST: return k + 1;
    case DECLINE: return -1;
    default: break;
    }
    return k;
}

static void policies(void)
{
    struct request r = {0};
    population *p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
    population *other = ga_population_clone(p);
    int i, s;
    other->chromosome_destructor = ga_chromosome_integer_deallocate;
    r.foreign.owner = ga_get_population_id(other);
    r.foreign.id = ga_get_entity_id_from_rank(other, 3);
    CHECK(r.foreign.id == ids[3] && !p->entity_array[0]);
    for (s = DUPLICATE; s <= DECLINE; ++s) {
        r.strategy = (enum strategy)s;
        r.calls = 0;
        CHECK(!trial_survival(p, choose, &r));
        CHECK(r.calls == 1 && p->size == 7 && p->orig_size == 3);
        for (i = 0; i < 7; ++i) {
            entity *e = p->entity_iarray[i];
            CHECK(tag(e) == i && e->fitness == scores[i] && !deaths[i]);
            CHECK(p->entity_array[ids[i]] == e);
        }
    }
    ga_extinction(other);
    r.calls = 0;
    p->elitism = GA_ELITISM_PARENTS_DIE;
    CHECK(!trial_survival(p, choose, &r));
    p->elitism = GA_ELITISM_PARENTS_SURVIVE;
    p->entity_iarray[6]->fitness = GA_MIN_FITNESS;
    CHECK(!trial_survival(p, choose, &r));
    p->entity_iarray[6]->fitness = scores[6];
    CHECK(!r.calls);
    r.strategy = BEST;
    CHECK(trial_survival(p, choose, &r));
    verify(p, 7, "304");
    p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
    r.strategy = CHILDREN;
    CHECK(trial_survival(p, choose, &r));
    verify(p, 7, "345");
    CHECK(r.calls == 2);
}

static int traced_rank(population *a, entity *x, population *b, entity *y)
{
    record(10 * tag(x) + tag(y));
    return ga_rank_fitness(a, x, b, y);
}

static void custom_rank(void)
{
    /* ga_rank_fitness returns 0 or 1. The forward sweep sees no negative
     * result. Record comparison pairs, then -(tag + 1) for each deletion. */
    static const int reference[] = {
        65, 54, 43, 32, 31, 30, 65, 54, 42, 41, 40,
        41, 12, 25, 56, -7, -6, -3, -2
    };
    const int length = sizeof reference / sizeof reference[0];
    population *p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
    p->rank = traced_rank;
    study_native(p, SERIAL);
    CHECK(events == length && !memcmp(reference, trace, sizeof reference));
    verify(p, 7, "304");

    p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
    p->rank = traced_rank;
    CHECK(!trial_survival(p, choose, NULL));
    CHECK(events == 0 && p->size == 7);
    CHECK(trial_survival(p, NULL, NULL));
    CHECK(events == length && !memcmp(reference, trace, length * sizeof *trace));
    verify(p, 7, "304");
}

static void run_rescore(population *p, enum backend backend)
{
#if !defined(W32_CRIPPLED) && !defined(GAUL_NO_FORK)
    if (backend == FORKED) {
        int fds[2], i;
        ssize_t bytes;
        CHECK(pipe(fds) == 0);
        report_fd = fds[1];
        study_native(p, backend);
        CHECK(close(report_fd) == 0);
        report_fd = -1;
        while ((bytes = read(fds[0], &i, sizeof i)) > 0) {
            CHECK(bytes == sizeof i && i >= 0 && i < 7);
            ++calls[i];
        }
        CHECK(bytes == 0 && close(fds[0]) == 0);
        return;
    }
#endif
    study_native(p, backend);
}

static void check_rescore(enum backend backend)
{
    /* Two pthread/fork workers: idle slots, exact batches, partial refills
     * and no offspring. Keep all scores visible except in the final case. */
    static const struct {
        int parents, capacity, failure;
        const char *order;
    } cases[] = {
        {0, 7, -1, "3045126"},
        {1, 7, -1, "0345126"},
        {2, 7, -1, "0134526"},
        {3, 7, -1, "0123456"},
        {5, 7, -1, "3041256"},
        {7, 7, -1, "3045126"},
        {3, 7,  1, "0234561"},
        {3, 3, -1, "012"}
    };
    size_t c;
#ifdef USE_OPENMP
    if (backend == SERIAL) expected_threads = omp_get_max_threads();
#endif
    for (c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        int i;
        population *p = fixture(GA_ELITISM_RESCORE_PARENTS, 7);
        p->orig_size = cases[c].parents;
        p->stable_size = cases[c].capacity;
        fail_tag = cases[c].failure;
        run_rescore(p, backend);
        for (i = 0; i < 7; ++i) {
            int expected = i < cases[c].parents;
            entity *e = p->entity_array[ids[i]];
            if (calls[i] != expected)
                fprintf(stderr, "%d parents, tag %d: %d calls, expected %d\n",
                        cases[c].parents, i, calls[i], expected);
            CHECK(calls[i] == expected);
            if (e) CHECK(e->fitness == (i == fail_tag ? GA_MIN_FITNESS :
                                        scores[i] + 100 * expected));
        }
        verify(p, 7, cases[c].order);
    }
    fail_tag = -1;
}

static void check_best(void)
{
    /* Each column names a winner. Equal maxima belong to the first
     * candidate in rank order, even if it entered the pool later. */
    static const struct {
        int parents, capacity;
        int winner[2], tied[2];
        const char *order;
    } cases[] = {
        {3, 3, {6, 0}, {-1, -1}, "306"},
        {0, 3, {6, 0}, {-1, -1}, "306"},
        {3, 7, {6, 0}, {-1, -1}, "3045126"},
        {3, 3, {2, 2}, {-1, -1}, "302"},
        {3, 2, {5, 0}, { 2, -1}, "05"},
        {3, 1, {0, 0}, { 4,  4}, "0"},
        {3, 1, {6, 0}, {-1, -1}, "06"}
    };
    size_t c;
    for (c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        int i, j;
        population *p = fixture(GA_ELITISM_BEST_SET_SURVIVE, 7);
        p->orig_size = cases[c].parents;
        p->stable_size = cases[c].capacity;
        for (i = 0; i < 7; ++i)
            for (j = 0; j < 2; ++j)
                p->entity_iarray[i]->fitvector[j] =
                    (i == cases[c].winner[j] || i == cases[c].tied[j]) ? -1 : -2;
        study_native(p, SERIAL);
        for (i = 0; i < 7; ++i) {
            entity *e = p->entity_array[ids[i]];
            CHECK(!calls[i]);
            if (e) CHECK(e->fitness == scores[i]);
        }
        verify(p, 7, cases[c].order);
    }

    /* With no vector objectives the scalar ranking fills every slot. */
    {
        population *p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
        p->elitism = GA_ELITISM_BEST_SET_SURVIVE;
        study_native(p, SERIAL);
        verify(p, 7, "304");
    }
}

static void check_pareto(void)
{
    static const struct {
        double vectors[7][2];
        const char *order;
    } cases[] = {
        /* Both copies of (2,2) survive alongside two incomparable extremes. */
        {{{4,1}, {1,0}, {2,2}, {1,4}, {2,1}, {1,1}, {2,2}}, "3026"},
        /* Equal vectors cannot eliminate one another, even above capacity. */
        {{{1,1}, {1,1}, {1,1}, {1,1}, {1,1}, {1,1}, {1,1}}, "3045126"},
        /* Tag 6 dominates 1 and 2 on different axes. Fill by scalar rank. */
        {{{0,0}, {2,1}, {1,2}, {0,0}, {0,0}, {0,0}, {2,2}}, "306"},
        /* Equal copies can both be dominated by a strictly better vector. */
        {{{0,0}, {1,1}, {1,1}, {0,0}, {0,0}, {0,0}, {2,2}}, "306"}
    };
    size_t c;
    for (c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        int i;
        population *p = fixture(GA_ELITISM_PARETO_SET_SURVIVE, 7);
        for (i = 0; i < 7; ++i)
            memcpy(p->entity_iarray[i]->fitvector, cases[c].vectors[i],
                   sizeof cases[c].vectors[i]);
        study_native(p, SERIAL);
        for (i = 0; i < 7; ++i) {
            entity *e = p->entity_array[ids[i]];
            CHECK(!calls[i]);
            if (e) {
                CHECK(e->fitness == scores[i]);
                CHECK(!memcmp(e->fitvector, cases[c].vectors[i], sizeof cases[c].vectors[i]));
            }
        }
        verify(p, 7, cases[c].order);
    }

    /* No vector objectives: retain the ordinary scalar cutoff. */
    {
        population *p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
        p->elitism = GA_ELITISM_PARETO_SET_SURVIVE;
        study_native(p, SERIAL);
        verify(p, 7, "304");
    }
}

/* Compare the intended result first. A known mismatch still has to pass
 * the full ID, ordering and lifetime checks before it can be reported. */
static int regression(const char *scenario, enum backend backend)
{
    population *p;
    const char *expected, *old = "304";
    char order[8];
    int i, count = 7, matches;

    if (!strcmp(scenario, "rescore")) {
        check_rescore(backend);
        return 0;
    } else if (!strcmp(scenario, "best")) {
        if (backend == SERIAL) {
            check_best();
            return 0;
        }
        p = fixture(GA_ELITISM_BEST_SET_SURVIVE, count);
        study_native(p, backend);
        expected = "306"; /* Objective winners 0 and 6 plus scalar winner 3. */
    } else if (!strcmp(scenario, "duplicates")) {
        CHECK(backend == SERIAL);
        check_pareto();
        return 0;
    } else {
        CHECK(!strcmp(scenario, "front"));
        p = fixture(GA_ELITISM_PARETO_SET_SURVIVE, count);
        study_native(p, backend);
        expected = "3045126";
        if (backend == SERIAL) old = NULL;
    }

    CHECK(p->size >= 0 && p->size <= count);
    for (i = 0; i < p->size; ++i) {
        entity *e = p->entity_iarray[i];
        int t = tag(e);
        CHECK(e->fitness == scores[t]);
        order[i] = '0' + t;
    }
    order[p->size] = '\0';
    for (i = 0; i < count; ++i) CHECK(calls[i] == 0);
    printf("tags %s (expected %s)\n", order, expected);
    matches = !strcmp(order, expected);
    if (!matches) CHECK(old && !strcmp(order, old));
    verify(p, count, matches ? expected : old);
    if (!matches) puts("Reproduced known defect at 0d7bf31");
    return matches ? 0 : 77;
}

int main(int argc, char **argv)
{
#ifdef USE_OPENMP
    /* Fixtures use ga_population_new directly, bypassing ga_genesis_*. */
    ga_init_openmp();
#endif
    if (argc == 2 && !strcmp(argv[1], "replace")) {
        replacement();
        return 0;
    }
    if (argc == 3) {
        static const char *names[] = {"serial", "pthreads", "fork", "mp", "mpi"};
        int i;
        for (i = SERIAL; i <= LOCAL_MPI; ++i)
            if (!strcmp(argv[2], names[i])) return regression(argv[1], (enum backend)i);
    }
    CHECK(argc == 1);
    legacy(SERIAL, "serial");
#ifdef HAVE_PTHREADS
    legacy(THREADED, "pthreads");
#endif
#if !defined(W32_CRIPPLED) && !defined(GAUL_NO_FORK)
    legacy(FORKED, "fork");
#endif
#ifdef HAVE_MPI
    legacy(LOCAL_MP, "mp-local");
    legacy(LOCAL_MPI, "mpi-local");
#endif
    policies();
    custom_rank();
    replacement();
    puts("Selection, rejection, ownership and steady-state checks passed.");
    return 0;
}
