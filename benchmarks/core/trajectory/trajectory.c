/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Sequential K5 worker. Each process owns one fixed-work experiment. */
#include <gaul.h>
#include "../../binary/tasks.h"
#include "../../continuous/tasks.h"
#include "../../multi/zdt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(3); } } while (0)
typedef struct { ga_mt19937 *rng; } trial;
static trial *context(population *p) { return p->data; }
#include "../../runner/mt_operators.h"

static binary_task binary;
static real_task real;
static int zdt, rejection, climb, local, calls, offset, swap_ties;
static GAchromosome_destructor deallocate;
static GAselect_one one;
static GAselect_two two;
static GAmutate mutation;
static GAcrossover crossing;
static GAseed initialise;

static void genome(entity *e, int n, char *out)
{
    int i;
    for (i = 0; i < n; ++i) out[i] = ga_bit_get(e->chromosome[0], i) ? '1' : '0';
    out[n] = 0;
}

static void number(double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    printf("%016llx", (unsigned long long)bits);
}

static unsigned char *stream(population *p, size_t *len)
{
    ga_mt19937 *mt = context(p)->rng;
    unsigned char *data;
    *len = mt ? ga_mt19937_state_size() : random_get_state_str_len();
    data = malloc(*len);
    CHECK(data);
    if (mt) CHECK(ga_mt19937_export(mt, data, *len));
    else memcpy(data, random_get_state_str(), *len);
    return data;
}

static int id(population *p, entity *e)
{
    int slot;
    if (!e) return -1;
    slot = ga_get_entity_id(p, e);
    CHECK(slot >= 0);
    return slot;
}

/* Unscored children have no fitness fields. The vector has already
   been freed on entry to the chromosome destructor. */
static void event(population *p, const char *name, entity *e, entity *a, entity *b, int scored)
{
    int i;
    printf("%d,%s,%d,%d,%d,%d,%d,%d,%d,", p->generation+offset, name, id(p,e),
           e ? ga_get_entity_rank(p,e) : -1, id(p,a), id(p,b), p->size, p->free_index, calls);
    if (e && binary) {
        char bits[257];
        genome(e, p->len_chromosomes, bits);
        fputs(bits, stdout);
    } else if (e) {
        for (i = 0; i < real.n; ++i) number(((double *)e->chromosome[0])[i]);
    }
    putchar(',');
    if (scored) number(e->fitness);
    putchar(',');
    if (scored && zdt) {
        number(e->fitvector[0]);
        number(e->fitvector[1]);
    }
    putchar(',');
    if (!strcmp(name, "boundary")) {
        size_t j, len;
        unsigned char *data = stream(p, &len);
        for (j = 0; j < len; ++j) printf("%02x", data[j]);
        free(data);
    }
    putchar('\n');
}

static boolean seed_item(population *p, entity *e)
{
    boolean ok = initialise(p,e);
    CHECK(ok);
    event(p,"seed",e,NULL,NULL,0);
    return ok;
}

static boolean pick_one(population *p, entity **a)
{
    boolean stop = one(p,a);
    event(p,stop ? "stop_one" : "select_one",NULL,stop ? NULL : *a,NULL,0);
    return stop;
}

static boolean pick_two(population *p, entity **a, entity **b)
{
    boolean stop = two(p,a,b);
    event(p,stop ? "stop_two" : "select_two",NULL,stop ? NULL : *a,stop ? NULL : *b,0);
    return stop;
}

static void cross(population *p, entity *a, entity *b, entity *c, entity *d)
{
    crossing(p,a,b,c,d);
    event(p,"daughter",c,a,b,0);
    event(p,"son",d,a,b,0);
}

static void change(population *p, entity *a, entity *c)
{
    mutation(p,a,c);
    event(p,"mutate",c,a,NULL,0);
}

static boolean flip(population *p, entity *a, entity *c, int chromosome, int allele)
{
    ga_bit_clone(c->chromosome[chromosome], a->chromosome[chromosome], p->len_chromosomes);
    ga_bit_invert(c->chromosome[chromosome], allele);
    event(p,"flip",c,a,NULL,0);
    return TRUE;
}

static void release(population *p, entity *e)
{
    event(p,"release",e,NULL,NULL,0);
    deallocate(p,e);
}

static boolean evaluate(population *p, entity *e)
{
    int reject = rejection && p->generation > 0 && (calls+1)%10 == 0;
    ++calls;
    if (binary) {
        char bits[257];
        genome(e, p->len_chromosomes, bits);
        e->fitness = binary_score(binary,bits,p->len_chromosomes);
        CHECK(e->fitness >= 0);
    } else {
        double *x = e->chromosome[0];
        CHECK(real_clip(&real,x) >= 0);
        if (zdt) {
            e->fitvector[0] = -x[0];
            e->fitvector[1] = -zdt_second(3,x);
            e->fitness = e->fitvector[0]+e->fitvector[1];
        } else e->fitness = -real_value(&real,x,real.n);
        CHECK(isfinite(e->fitness));
    }
    event(p,reject ? "reject" : local ? "local" : "evaluate",e,NULL,NULL,1);
    return reject ? FALSE : TRUE;
}

static boolean boundary(int generation, population *p)
{
    int i;
    CHECK(generation == p->generation && p->size > 0);
    if (swap_ties && generation == 1) {
        for (i = 1; i+1 < p->size; ++i) {
            entity **a = p->entity_iarray+i;
            if (a[0]->fitness == a[1]->fitness) {
                entity *tmp = a[0];
                a[0] = a[1];
                a[1] = tmp;
                break;
            }
        }
        CHECK(i+1 < p->size);
    }
    event(p,"boundary",NULL,NULL,NULL,0);
    for (i = 0; i < p->size; ++i) {
        entity *e = p->entity_iarray[i];
        CHECK(ga_get_entity_rank(p,e) == i);
        event(p,"member",e,NULL,NULL,1);
    }
    return TRUE;
}

/* Private native sidecar for the fixed, single-chromosome binary fixture.
   The GAUL population file alone cannot reproduce the ID allocator. */
static void save(population *p)
{
    int i, header[] = {p->generation,calls,p->max_size,p->free_index,binary,context(p)->rng != NULL};
    size_t len;
    unsigned char *data = stream(p,&len);
    FILE *f = fopen("state.bin","wbx");
    CHECK(f && ga_population_write(p,"population.dat"));
    CHECK(fwrite(header,sizeof header,1,f) == 1);
    for (i = 0; i < p->size; ++i) {
        int slot = id(p,p->entity_iarray[i]);
        CHECK(fwrite(&slot,sizeof slot,1,f) == 1);
    }
    CHECK(fwrite(data,1,len,f) == len && fclose(f) == 0);
    free(data);
}

static void restore(population *p)
{
    int i, header[6], slots[100];
    ga_mt19937 *mt = context(p)->rng;
    size_t len = mt ? ga_mt19937_state_size() : random_get_state_str_len();
    unsigned char *data = malloc(len);
    FILE *f = fopen("state.bin","rb");
    population *saved = ga_population_read("population.dat");
    CHECK(saved && saved->size == 100 && saved->num_chromosomes == 1 &&
          saved->len_chromosomes == p->len_chromosomes && p->size == 0);
    CHECK(data && f && fread(header,sizeof header,1,f) == 1 && header[0] == 1 &&
          header[1] == 290 && header[2] == p->max_size && header[3] >= 0 &&
          header[3] < p->max_size && header[4] == (int)binary && header[5] == (mt != NULL));
    CHECK(fread(slots,sizeof slots,1,f) == 1 && fread(data,1,len,f) == len &&
          fgetc(f) == EOF && fclose(f) == 0);
    for (i = 0; i < saved->size; ++i) {
        entity *e = ga_get_free_entity(p), *src = saved->entity_iarray[i];
        ga_bit_clone(e->chromosome[0],src->chromosome[0],p->len_chromosomes);
        e->fitness = src->fitness;
    }
    CHECK(ga_extinction(saved));
    memset(p->entity_array,0,p->max_size*sizeof(*p->entity_array));
    for (i = 0; i < p->size; ++i) {
        CHECK(slots[i] >= 0 && slots[i] < p->max_size && !p->entity_array[slots[i]]);
        p->entity_array[slots[i]] = p->entity_iarray[i];
    }
    offset = header[0];
    calls = header[1];
    p->free_index = header[3];
    if (mt) CHECK(ga_mt19937_import(mt,data,len));
    else random_set_state_str((char *)data);
    free(data);
}

int main(int argc, char **argv)
{
    trial t = {0};
    population *p;
    const char *name;
    int n, mt, split, resume, policy = GA_ELITISM_PARENTS_DIE;
    unsigned seed;
    if (argc != 5) return 2;
    name = argv[1];
    seed = (unsigned)strtoul(argv[2],NULL,10);
    split = !strcmp(argv[3],"save");
    resume = !strcmp(argv[3],"resume");
    swap_ties = !strcmp(argv[3],"swap");
    CHECK(split || resume || swap_ties || !strcmp(argv[3],"run"));
    n = atoi(argv[4]);
    CHECK(n == 100 || n == 1000);
    mt = !strcmp(name,"mt19937");
    zdt = !strcmp(name,"zdt3") || !strcmp(name,"best_set");
    rejection = !strcmp(name,"reject");
    climb = !strcmp(name,"climb");
    binary = binary_lookup(name);
    if (split || resume) CHECK((binary || mt) && n == 100);
    if (!strcmp(name,"survive")) policy = GA_ELITISM_PARENTS_SURVIVE;
    else if (!strcmp(name,"one_parent")) policy = GA_ELITISM_ONE_PARENT_SURVIVES;
    else if (!strcmp(name,"rescore")) policy = GA_ELITISM_RESCORE_PARENTS;
    else if (zdt) policy = !strcmp(name,"best_set") ? GA_ELITISM_BEST_SET_SURVIVE :
                                                      GA_ELITISM_PARETO_SET_SURVIVE;
    else CHECK(binary || mt || rejection || climb || !strcmp(name,"rosenbrock"));
    random_seed(seed);
    if (mt) { t.rng = ga_mt19937_create(seed); CHECK(t.rng); }
    if (zdt || !strcmp(name,"rosenbrock")) {
        if (zdt) { real.n = ZDT_DIM; real.lo = 0; real.hi = 1; }
        else CHECK(real_init(&real,"rosenbrock",20));
        p = ga_genesis_double(n,1,real.n,boundary,NULL,NULL,NULL,evaluate,
            ga_seed_double_random,NULL,ga_select_one_bestof2,ga_select_two_bestof2,
            ga_mutate_double_singlepoint_randomize,ga_crossover_double_doublepoints,NULL,&t);
        CHECK(p);
        ga_population_set_allele_min_double(p,real.lo);
        ga_population_set_allele_max_double(p,real.hi);
        if (zdt) CHECK(ga_population_set_fitness_dimensions(p,2));
    } else {
        if (!binary) binary = ONEMAX;
        p = ga_genesis_bitstring(n,1,binary == TRAP5 ? 65 : 64,boundary,NULL,NULL,NULL,evaluate,
            mt ? seed_bits : ga_seed_bitstring_random,NULL,
            mt ? select_one : ga_select_one_bestof2,mt ? select_two : ga_select_two_bestof2,
            mt ? mutate : ga_mutate_bitstring_singlepoint,
            mt ? crossover : ga_crossover_bitstring_doublepoints,NULL,&t);
        CHECK(p);
    }
    ga_population_set_parameters(p,GA_SCHEME_DARWIN,policy,0.9,0.1,0);
    initialise = p->seed; p->seed = seed_item;
    one = p->select_one; p->select_one = pick_one;
    two = p->select_two; p->select_two = pick_two;
    mutation = p->mutate; p->mutate = change;
    crossing = p->crossover; p->crossover = cross;
    deallocate = p->chromosome_destructor; p->chromosome_destructor = release;
    if (resume) restore(p);
    CHECK(ga_evolution(p,split ? 1 : 3-offset) == (split ? 1 : 3-offset));
    if (climb) {
        entity *best = ga_entity_clone(p,p->entity_iarray[0]);
        local = 1;
        ga_population_set_hillclimbing_parameters(p,flip);
        CHECK(ga_next_ascent_hillclimbing(p,best,n) == n);
        ++offset;
        boundary(3,p);
    }
    /* The native codec requires its matching built-in destructor. */
    p->chromosome_destructor = deallocate;
    if (split) save(p);
    CHECK(ga_extinction(p));
    if (mt) ga_mt19937_destroy(t.rng);
    return fflush(stdout) == 0 ? 0 : 1;
}
