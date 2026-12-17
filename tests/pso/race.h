/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Positive-weight CMA-ES following Hansen (2011), Appendix A. */
typedef double matrix[MAX_DIM][MAX_DIM];

/* Cyclic Jacobi rotations for the symmetric covariance. */
static int decompose(matrix cov, matrix basis, double *scale, int d)
{
    matrix a;
    double low, high, lift;
    int i, j, k, sweep;
    memcpy(a, cov, sizeof(a));
    for (i = 0; i < d; ++i)
        for (j = 0; j < d; ++j) basis[i][j] = i == j;
    for (sweep = 0; sweep < 40; ++sweep) {
        int changed = 0;
        for (i = 0; i < d; ++i) for (j = i+1; j < d; ++j) {
            double q, u, c, s;
            if (fabs(a[i][j]) <= 1e-13*sqrt(fabs(a[i][i]))*sqrt(fabs(a[j][j]))) continue;
            q = (a[j][j]-a[i][i])/(2*a[i][j]);
            u = copysign(1.0, q)/(fabs(q)+sqrt(1+q*q));
            c = 1/sqrt(1+u*u);
            s = c*u;
            a[i][i] -= u*a[i][j];
            a[j][j] += u*a[i][j];
            a[i][j] = a[j][i] = 0;
            for (k = 0; k < d; ++k) {
                double x = basis[k][i], y = basis[k][j];
                basis[k][i] = c*x-s*y;
                basis[k][j] = s*x+c*y;
                if (k == i || k == j) continue;
                x = a[k][i];
                y = a[k][j];
                a[k][i] = a[i][k] = c*x-s*y;
                a[k][j] = a[j][k] = s*x+c*y;
            }
            changed = 1;
        }
        if (!changed) break;
    }
    CHECK(sweep < 40);
    /* A long plateau can exhaust the precision of small eigenvalues.
     * Shift C and its spectrum together, preserving the eigenvectors. */
    low = high = a[0][0];
    for (i = 1; i < d; ++i) {
        low = fmin(low, a[i][i]);
        high = fmax(high, a[i][i]);
    }
    CHECK(high > 0 && low >= -1e-10*high);
    lift = fmax(0, (high*1e-12-low)/(1-1e-12));
    for (i = 0; i < d; ++i) {
        cov[i][i] += lift;
        CHECK(a[i][i]+lift > 0);
        scale[i] = sqrt(a[i][i]+lift);
    }
    return lift > 0;
}

static void race_contract(void)
{
    matrix a = {{4, 1, -2}, {1, 3, 0}, {-2, 0, 5}}, basis;
    double scale[3];
    int i, j, k;
    CHECK(!decompose(a, basis, scale, 3));
    for (i = 0; i < 3; ++i) for (j = 0; j < 3; ++j) {
        double value = 0, dot = 0;
        for (k = 0; k < 3; ++k) {
            double term = basis[i][k]*basis[j][k];
            dot += term;
            value += term*scale[k]*scale[k];
        }
        CHECK(fabs(dot-(i == j)) < 1e-12 && fabs(value-a[i][j]) < 1e-11);
    }
    a[0][0] = 1;
    a[0][1] = a[1][0] = 0;
    a[1][1] = -1e-18;
    CHECK(decompose(a, basis, scale, 2));
    CHECK(scale[1] > 0 && fabs(scale[1]/scale[0]-1e-6) < 1e-15);
}

static void cma_search(trial *t, ga_mt19937 *rng)
{
    matrix cov = {{0}}, basis = {{0}}, y, z;
    double mean[MAX_DIM], pc[MAX_DIM] = {0}, ps[MAX_DIM] = {0}, scale[MAX_DIM];
    double score[MAX_DIM], w[MAX_DIM], total = 0, mass = 0, sigma = 1.0, longest = 1;
    int d = t->dim, lambda = 4+(int)(3*log((double)d)), mu = lambda/2;
    int rank[MAX_DIM], i, j, k, g;
    double cs, damp, cc, one, multi, chi;
    CHECK(lambda <= MAX_DIM);
    for (k = 0; k < mu; ++k) {
        w[k] = log(0.5*(lambda+1))-log(k+1.0);
        total += w[k];
    }
    for (k = 0; k < mu; ++k) {
        w[k] /= total;
        mass += w[k]*w[k];
    }
    mass = 1/mass;
    cs = (mass+2)/(d+mass+5);
    damp = 1+2*fmax(0,sqrt((mass-1)/(d+1))-1)+cs;
    cc = (4+mass/d)/(d+4+2*mass/d);
    one = 2/((d+1.3)*(d+1.3)+mass);
    multi = fmin(1-one, 2*(mass-2+1/mass)/((d+2)*(d+2)+mass));
    chi = sqrt((double)d)*(1-0.25/d+1.0/(21*d*d));
    memcpy(mean, t->point, d*sizeof(double));
    for (i = 0; i < d; ++i) cov[i][i] = basis[i][i] = scale[i] = 1;
    for (g = 0; !t->test->done; ++g) {
        double dy[MAX_DIM] = {0}, dz[MAX_DIM] = {0}, norm = 0, keep;
        int gate;
        if (restart_due(t)) return;
        if (g && g%10 == 0) {
            t->test->lifts += decompose(cov, basis, scale, d);
            longest = scale[0];
            for (i = 1; i < d; ++i) longest = fmax(longest, scale[i]);
            /* Keep sigma^2 C invariant and rescale its evolution path.
             * The whitened step-size path is already dimensionless. */
            if (longest > 1e10 || longest < 1e-10) {
                for (i = 0; i < d; ++i) {
                    scale[i] /= longest;
                    pc[i] /= longest;
                    for (j = 0; j < d; ++j) cov[i][j] /= longest*longest;
                }
                sigma *= longest;
                longest = 1;
            }
        }
        /* Ranking clipped points can reward ever larger unbounded steps.
         * Keep the largest sampling standard deviation within the box half-width. */
        if (sigma*longest > limit) {
            sigma = limit/longest;
            ++t->test->caps;
        }
        for (k = 0; k < lambda; ++k) {
            double x[MAX_DIM];
            for (i = 0; i < d; i += 2) {
                double radius = sqrt(-2*log(1-uniform(rng)));
                double angle = 6.283185307179586*uniform(rng);
                z[k][i] = radius*cos(angle);
                z[k][i+1] = radius*sin(angle);
            }
            for (i = 0; i < d; ++i) {
                y[k][i] = 0;
                for (j = 0; j < d; ++j)
                    y[k][i] += basis[i][j]*scale[j]*z[k][j];
                x[i] = bound(mean[i]+sigma*y[k][i], limit);
            }
            score[k] = evaluate(t, x);
            if (t->test->done) return;
            for (i = k; i && score[k] < score[rank[i-1]]; --i) rank[i] = rank[i-1];
            rank[i] = k;
        }
        for (i = 0; i < d; ++i) {
            for (k = 0; k < mu; ++k) {
                dy[i] += w[k]*y[rank[k]][i];
                dz[i] += w[k]*z[rank[k]][i];
            }
            mean[i] = bound(mean[i]+sigma*dy[i], limit);
        }
        for (i = 0; i < d; ++i) {
            double v = 0;
            for (j = 0; j < d; ++j) v += basis[i][j]*dz[j];
            ps[i] = (1-cs)*ps[i]+sqrt(cs*(2-cs)*mass)*v;
            norm += ps[i]*ps[i];
        }
        norm = sqrt(norm);
        gate = norm < (1.4+2.0/(d+1))*chi*sqrt(1-pow(1-cs,2.0*(g+1)));
        for (i = 0; i < d; ++i)
            pc[i] = (1-cc)*pc[i]+gate*sqrt(cc*(2-cc)*mass)*dy[i];
        keep = 1-one-multi+(1-gate)*one*cc*(2-cc);
        for (i = 0; i < d; ++i) for (j = 0; j <= i; ++j) {
            double sum = 0;
            for (k = 0; k < mu; ++k)
                sum += w[k]*y[rank[k]][i]*y[rank[k]][j];
            cov[i][j] = keep*cov[i][j]+one*pc[i]*pc[j]+multi*sum;
            cov[j][i] = cov[i][j];
        }
        sigma *= exp(cs/damp*(norm/chi-1));
    }
}

static int run_race(const char *method, int d, int seed, const char *function, int time_only, int policy)
{
    const char *names[] = {"hill", "pso-hill", "hybrid", "cma"};
    trial t = {0};
    race r = {0};
    geometry shape = {0};
    ga_mt19937 *rng;
    int i, j;
    CHECK((d == 20 || d == 40) && seed >= 130);
    while (r.method < 4 && strcmp(names[r.method], method)) ++r.method;
    CHECK(r.method < 4);
    CHECK(policy < 0 || r.method == 1 || r.method == 3);
    r.policy = policy < 0 ? BASELINE : policy;
    r.anchor = r.saved = DBL_MAX;
    r.time_only = time_only;
    if (!function) {
        t.function = ELLIPSOID;
        for (i = 0; i < d; ++i)
            for (j = 0; j < d; ++j) CHECK(scanf("%lf", &r.rotation[i][j]) == 1);
    } else if (!strcmp(function, "rosenbrock")) t.function = ROSENBROCK;
    else if (!strcmp(function, "rastrigin")) t.function = RASTRIGIN;
    else if (!strcmp(function, "shifted")) t.function = SHIFTED;
    else if (!strcmp(function, "ackley")) t.function = ACKLEY;
    else if (!strcmp(function, "griewank")) t.function = GRIEWANK;
    else if (!strcmp(function, "schwefel")) t.function = SCHWEFEL;
    else CHECK(0);
    t.test = &r;
    t.dim = d;
    t.count = 20;
    t.best = DBL_MAX;
    t.budget = 2000000;
    t.policy = REFLECT;
    t.controls = OBSERVE | RESTART;
    t.c1 = 2;
    t.c2 = 1;
    t.cap = limit;
    t.inertia = 0.7298;
    t.local = HILL_SEARCH;
    t.block = 2000;
    t.joint = REBASE;
    t.learning = t.adaptive = t.allocation = 1;
    prepare(&t);
    t.clock_start = seconds();
    rng = ga_mt19937_create(seed);
    CHECK(rng);
    if (r.method != 3) {
        geometry_init(&shape, d, COVARIANCE, seed);
        t.shape = &shape;
    }
    do {
        t.budget = 2000000;
        CHECK(t.calls < t.budget);
        if (t.calls) {
            CHECK(restart_due(&t));
            if (t.best < r.saved) {
                r.saved = t.best;
                memcpy(r.elite, t.point, d*sizeof(double));
            }
            /* Charge a restart only when its first evaluation finishes.
             * The archive survives even an entirely independent start. */
            r.pending = 1;
            t.best = DBL_MAX;
            r.anchor = DBL_MAX;
            if (r.policy == JUMP) {
                double x[MAX_DIM];
                r.probing = 1;
                t.best = r.saved;
                memcpy(t.point, r.elite, d*sizeof(double));
                for (i = 0; i < 2000 && !r.done; ++i) {
                    memcpy(x, t.point, d*sizeof(double));
                    x[i%d] = limit*(2*uniform(rng)-1);
                    evaluate(&t, x);
                }
                r.probing = 0;
                if (r.done) break;
            }
            if (t.shape) {
                ga_mt19937_destroy(shape.rng);
                memset(&shape, 0, sizeof(shape));
                geometry_init(&shape, d, COVARIANCE, seed+(r.resets+r.pending)*1009u);
            }
            t.local = HILL_SEARCH;
            r.progress = t.calls;
        }
        for (i = 0; i < t.count; ++i)
            for (j = 0; j < d; ++j) t.initial[i][j] = limit*(2*uniform(rng)-1);
        if (t.calls && r.policy >= KEEP_BEST)
            memcpy(t.initial[0], r.policy == JUMP ? t.point : r.elite, d*sizeof(double));
        if (r.method == 1 || r.method == 2) {
            random_seed(seed+(r.resets+r.pending)*1009u);
            swarm(&t, rng);
        } else {
            for (i = 0; i < t.count; ++i) evaluate(&t, t.initial[i]);
            if (r.method == 3) cma_search(&t, rng);
            else {
                local_context ctx = {0};
                while (!r.done) gaul_search(&t, &ctx);
            }
        }
    } while (!r.done);
    CHECK(r.done);
    for (i = time_only ? 4 : 0; i < 8; ++i) {
        race_mark *m = &r.marks[i];
        CHECK(m->best == objective(&t, m->point));
        if (policy >= 0) printf("%d,%d,%d,", m->resets, m->jumps, m->gains);
        if (function) printf("%d,%d,", r.lifts, r.caps);
        printf("%.17g,%d,%.17g,%d,%d,%d,%.17g,%.17g,", r.initial,
               r.hit_time ? t.hit : 0, r.hit_time, r.hill, r.simplex,
               m->calls, m->elapsed, m->best);
        for (j = 0; j < d; ++j) printf("%s%.17g", j ? " " : "", m->point[j]);
        putchar('\n');
    }
    ga_mt19937_destroy(rng);
    if (t.shape) ga_mt19937_destroy(shape.rng);
    return 0;
}
