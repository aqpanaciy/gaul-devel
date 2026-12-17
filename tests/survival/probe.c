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
    case FORKED: {
        int ids[2], fds[4], i;
        pid_t pid[2];
        if (pipe(fds) || pipe(fds + 2)) abort();
        gaul_survival_forked(pop, 2, ids, pid, fds);
        for (i = 0; i < 4; ++i) close(fds[i]);
        return;
    }
#endif
#ifdef HAVE_MPI
    case LOCAL_MP:
        gaul_survival_mp(pop);
        return;
    case LOCAL_MPI:
        gaul_survival_mpi(pop);
        return;
#endif
    default:
        abort();
    }
}
