#ifndef SURVIVAL_STUDY_H
#define SURVIVAL_STUDY_H
#include <gaul.h>

enum backend { SERIAL, THREADED, FORKED, LOCAL_MP, LOCAL_MPI };
GAULFUNC void study_native(population *pop, enum backend backend);

struct key {
    unsigned owner;
    int id;
};

struct candidate {
    struct key key;
    double fitness;
    boolean parent;
};

typedef int (*selector)(const struct candidate *, int count, int target,
                        struct key *out, void *context);
boolean trial_survival(population *pop, selector choose, void *context);
#endif
