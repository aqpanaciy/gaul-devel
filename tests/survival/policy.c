#include "study.h"
#include <stdlib.h>
#include <float.h>

/* One synchronous call at the serial post-evaluation boundary. */
boolean trial_survival(population *pop, selector choose, void *context)
{
    struct candidate *view;
    struct key *out;
    unsigned char *keep;
    unsigned owner;
    int i, j, count = pop->size, target = pop->stable_size;
    boolean ok = FALSE;

    if (!choose) {
        study_native(pop, SERIAL);
        return TRUE;
    }
    if (pop->elitism != GA_ELITISM_PARENTS_SURVIVE ||
        pop->rank != ga_rank_fitness || pop->fitness_dimensions ||
        pop->orig_size < 0 || pop->orig_size > count ||
        count <= 0 || target <= 0) return FALSE;
    if (target > count) target = count;

    view = calloc(count, sizeof *view);
    out = calloc(target, sizeof *out);
    keep = calloc(pop->max_size, sizeof *keep);
    if (!view || !out || !keep) goto done;

    owner = ga_get_population_id(pop);
    for (i = 0; i < count; ++i) {
        double f = pop->entity_iarray[i]->fitness;
        if (!(f > GA_MIN_FITNESS && f <= DBL_MAX)) goto done;
        view[i].key.owner = owner;
        view[i].key.id = ga_get_entity_id_from_rank(pop, i);
        view[i].fitness = f;
        view[i].parent = i < pop->orig_size;
    }
    for (i = 0; i < target; ++i) out[i].id = -1;
    if (choose(view, count, target, out, context) != target) goto done;

    for (i = 0; i < target; ++i) {
        int id = out[i].id;
        if (out[i].owner != owner || id < 0 || id >= pop->max_size ||
            !pop->entity_array[id] || keep[id]) goto done;
        keep[id] = 1;
    }

    /* Preserve input order for ties regardless of nomination order. */
    for (j = count - 1; j >= 0; --j)
        if (!keep[view[j].key.id]) ga_entity_dereference_by_rank(pop, j);
    ga_population_sort(pop);
    ok = TRUE;
done:
    free(keep);
    free(out);
    free(view);
    return ok;
}
