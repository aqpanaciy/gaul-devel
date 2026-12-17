#include "../../src/ga_optim.c"
#include "study.h"

GAULFUNC void study_native(population *pop, enum backend backend)
{
    switch (backend) {
    case SERIAL:
        gaul_survival(pop);
        return;
#ifdef HAVE_PTHREADS
    case THREADED: {
        threaddata_t slots[2];
        gaul_survival_threaded(pop, 2, slots);
        return;
    }
#endif
#if !defined(W32_CRIPPLED) && !defined(GAUL_NO_FORK)
    case FORKED:
        gaul_survival_forked(pop, 2);
        return;
#endif
    default:
        abort();
    }
}
