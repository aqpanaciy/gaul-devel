/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gaul.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "Replacement line %d: %s\n", __LINE__, #test); \
  exit(EXIT_FAILURE); \
} } while (0)

static int ids[8], releases[8], ranks;
static int *tag(entity *e) { return e->chromosome[0]; }

static void release(void *data)
{
  int i = *(int *)data;
  CHECK(i >= 0 && i < 8 && ++releases[i] == 1);
  free(data);
}

static entity *identify(population *p, entity *e, int i)
{
  int *data = malloc(sizeof *data);
  CHECK(data);
  *data = *tag(e) = i;
  CHECK(ga_entity_set_data(p, e, slink_append(NULL, data)));
  ids[i] = ga_get_entity_id(p, e);
  return e;
}

static population *fixture(int residents, int count)
{
  population *p = ga_genesis_integer(3, 1, 1, NULL, NULL, release, NULL, NULL,
                                    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
  int i;
  memset(releases, 0, sizeof releases);
  for (i = 0; i < count; ++i)
    identify(p, ga_get_free_entity(p), i)->fitness = 9-2*i;
  p->orig_size = residents;
  return p;
}

static void verify(population *p, int residents, int count, const char *order)
{
  int i;
  CHECK(p->orig_size == residents && p->size == (int)strlen(order));
  for (i = 0; i < p->size; ++i) {
    int t = order[i]-'0';
    entity *e = p->entity_iarray[i];
    CHECK(*tag(e) == t && p->entity_array[ids[t]] == e);
    CHECK(*(int *)slink_data(e->data) == t);
  }
  for (i = p->size; i < count; ++i) CHECK(!p->entity_iarray[i]);
  for (i = 0; i < count; ++i) {
    CHECK(releases[i] == (strchr(order, '0'+i) == NULL));
    if (releases[i]) CHECK(!p->entity_array[ids[i]]);
  }
}

static void finish(population *p, int count)
{
  int i;
  ga_extinction(p);
  for (i = 0; i < count; ++i) CHECK(releases[i] == 1);
}

static int lower_first(population *p, entity *a, population *q, entity *b)
{
  CHECK(p == q);
  ++ranks;
  return (a->fitness < b->fitness) - (a->fitness > b->fitness);
}

static void ordered(void)
{
  population *p = fixture(3, 6);
  unsigned next;
  random_seed(87);
  next = random_rand();
  random_seed(87);
  p->entity_iarray[4]->fitness = 7;
  p->entity_iarray[5]->fitness = 11;
  ga_replace_worst(p, p->entity_array[ids[4]]);
  verify(p, 3, 6, "01435");
  ga_replace_worst(p, p->entity_array[ids[3]]);
  verify(p, 3, 6, "0135");
  ga_replace_worst(p, p->entity_array[ids[5]]);
  verify(p, 3, 6, "501");
  CHECK(random_rand() == next);
  finish(p, 6);

  p = fixture(3, 4);
  p->rank = lower_first;
  p->entity_iarray[3]->fitness = 5;
  ranks = 0;
  ga_replace_by_fitness(p, p->entity_iarray[3]);
  CHECK(!ranks);
  verify(p, 3, 4, "013");
  finish(p, 4);
}

static void rejected(GAreplace replace)
{
  const double invalid[] = {GA_MIN_FITNESS, NAN, INFINITY, -INFINITY};
  unsigned next;
  size_t i;
  random_seed(88);
  next = random_rand();
  random_seed(88);
  for (i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
    population *p = fixture(3, 4);
    p->entity_iarray[3]->fitness = invalid[i];
    replace(p, p->entity_iarray[3]);
    verify(p, 3, 4, "012");
    finish(p, 4);
  }
  {
    population *p = fixture(0, 1);
    replace(p, p->entity_iarray[0]);
    verify(p, 0, 1, "");
    finish(p, 1);
  }
  CHECK(random_rand() == next);
}

static void custom(GAreplace replace)
{
  /* Ascending scores 1, 3, 5 and a child tied at 3. */
  static const char *expected[] = {"132", "032", "013"};
  int seed, seen = 0;
  for (seed = 1; seed <= 64 && seen != 7; ++seed) {
    int i, victim;
    unsigned next;
    population *p = fixture(3, 4);
    p->rank = lower_first;
    for (i = 0; i < 3; ++i) p->entity_iarray[i]->fitness = 1+2*i;
    random_seed(seed);
    victim = replace == ga_replace_random ? (int)random_int(3) : 2;
    next = random_rand();
    random_seed(seed);
    ranks = 0;
    replace(p, p->entity_iarray[3]);
    CHECK(ranks && random_rand() == next);
    verify(p, 3, 4, expected[victim]);
    finish(p, 4);
    seen |= 1 << victim;
    if (replace == ga_replace_worst) break;
  }
  if (replace == ga_replace_random) CHECK(seen == 7);
}

static boolean select_one(population *p, entity **a)
{
  *a = p->entity_iarray[0];
  return TRUE;
}

static boolean select_two(population *p, entity **a, entity **b)
{
  *b = p->entity_iarray[0];
  return select_one(p, a);
}

static void cross(population *p, entity *a, entity *b, entity *daughter, entity *son)
{
  CHECK(a == b);
  identify(p, son, 1);
  identify(p, daughter, 2);
}

static void mutate(population *p, entity *a, entity *child)
{
  CHECK(*tag(a) == 0);
  identify(p, child, 3);
}

static boolean evaluate(population *p, entity *child)
{
  (void)p;
  child->fitness = 9-*tag(child);
  return TRUE;
}

static GAreplace policy;
static int step;
static void observe(population *p, entity *child)
{
  static const char *after[] = {"123", "23", "3"};
  CHECK(step < 3 && *tag(child) == step+1);
  policy(p, child);
  verify(p, 1, 4, after[step]);
  ++step;
}

static void steady(GAreplace replace)
{
  population *p = fixture(1, 1);
  unsigned next;
  p->stable_size = 1;
  p->select_one = select_one;
  p->select_two = select_two;
  p->crossover = cross;
  p->mutate = mutate;
  p->evaluate = evaluate;
  p->replace = observe;
  policy = replace;
  random_seed(89);
  if (replace == ga_replace_random)
    for (step = 0; step < 3; ++step) (void)random_int(1);
  next = random_rand();
  random_seed(89);
  step = 0;
  CHECK(!ga_evolution_steady_state(p, 1));
  CHECK(step == 3 && random_rand() == next);
  finish(p, 4);
}

static void roundtrip(GAreplace replace, char *name, int id)
{
  char path[] = "replacement.dat";
  population *p = fixture(3, 3), *copy;
  CHECK(ga_funclookup_label_to_id(name) == id);
  CHECK(!strcmp(ga_funclookup_id_to_label(id), name));
  p->replace = replace;
  CHECK(ga_population_write(p, path));
  copy = ga_population_read(path);
  CHECK(copy && copy->replace == replace && copy->rank == ga_rank_fitness);
  CHECK(copy->size == 3 && *tag(copy->entity_iarray[2]) == 2);
  CHECK(remove(path) == 0);
  ga_extinction(copy);
  finish(p, 3);
}

int main(void)
{
  GAreplace operators[] = {ga_replace_worst, ga_replace_random};
  int i;
  ordered();
  for (i = 0; i < 2; ++i) {
    rejected(operators[i]);
    custom(operators[i]);
    steady(operators[i]);
  }
  CHECK(ga_funclookup_label_to_id("ga_rank_fitness") == 80);
  CHECK(ga_funclookup_label_to_id("ga_chromosome_list_to_string") == 116);
  roundtrip(ga_replace_by_fitness, "ga_replace_by_fitness", 79);
  roundtrip(ga_replace_worst, "ga_replace_worst", 117);
  roundtrip(ga_replace_random, "ga_replace_random", 118);
  return 0;
}
