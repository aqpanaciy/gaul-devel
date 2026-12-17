#include "study.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #test); exit(1); \
} } while (0)

static const double scores[] = {9, 7, 3, 10, 9, 8, 2};
static int deaths[7], ids[7];
static int trace[128], events;

static void record(int event)
{
    CHECK(events < 128);
    trace[events++] = event;
}

static int tag(entity *e)
{
    return ((int *)e->chromosome[0])[0];
}

static void destroy(population *p, entity *e)
{
    record(-1 - tag(e));
    CHECK(++deaths[tag(e)] == 1);
    ga_chromosome_integer_deallocate(p, e);
}

static boolean rescore(population *p, entity *e)
{
    (void)p;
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

static void verify(population *p, int count, const char *order)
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
    ga_extinction(p);
    for (i = 0; i < count; ++i) CHECK(deaths[i] == 1);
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
        if (mode == GA_ELITISM_PARETO_SET_SURVIVE && backend == SERIAL)
            order = "3045126";
        if (mode == GA_ELITISM_RESCORE_PARENTS) {
            order = backend == THREADED ? "0123456" :
                    backend == FORKED ? "3045126" : "3456012";
            for (i = 0; i < 7; ++i) {
                int changed = backend == FORKED || (backend == THREADED ? i < 3 : i >= 3);
                CHECK(p->entity_array[ids[i]]->fitness == scores[i] + 100 * changed);
            }
        }
        printf("%s mode %d:", name, mode);
        for (i = 0; i < p->size; ++i) printf(" %d", tag(p->entity_iarray[i]));
        puts("");
        verify(p, 7, order);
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
    int reference[128], length;
    population *p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
    p->rank = traced_rank;
    study_native(p, SERIAL);
    length = events;
    CHECK(length > 4);
    memcpy(reference, trace, length * sizeof *trace);
    verify(p, 7, "304");

    p = fixture(GA_ELITISM_PARENTS_SURVIVE, 7);
    p->rank = traced_rank;
    CHECK(!trial_survival(p, choose, NULL));
    CHECK(events == 0 && p->size == 7);
    CHECK(trial_survival(p, NULL, NULL));
    CHECK(events == length && !memcmp(reference, trace, length * sizeof *trace));
    verify(p, 7, "304");
}

int main(void)
{
    population *p;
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
    /* Characterize the existing steady-state replacement separately. */
    p = fixture(GA_ELITISM_PARENTS_SURVIVE, 4);
    ga_replace_by_fitness(p, p->entity_iarray[3]);
    verify(p, 4, "302");
    puts("Selection, rejection, ownership and steady-state checks passed.");
    return 0;
}
