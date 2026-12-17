/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Private Hill proposal state. No objective-specific information enters it. */
enum { ISOTROPIC = 1, DIAGONAL, DIRECTION, COVARIANCE, SCHEDULED };

struct geometry_state {
    ga_mt19937 *rng;
    int mode, d, attempts, accepted;
    double sigma, parent[MAX_DIM], path[MAX_DIM];
    double cov[MAX_DIM][MAX_DIM], lower[MAX_DIM][MAX_DIM];
};

static void geometry_init(geometry *g, int d, int mode, unsigned seed)
{
    int i;
    CHECK(d >= 2 && d <= MAX_DIM && !(d%2));
    g->mode = mode;
    g->d = d;
    g->sigma = 0.1;
    g->rng = ga_mt19937_create(seed ^ 0x9e3779b9u);
    CHECK(g->rng);
    for (i = 0; i < d; ++i) g->cov[i][i] = g->lower[i][i] = 1;
}

/* Refresh the sampling factor every D accepted proposals. Only the lower
 * triangle of the symmetric covariance is stored. */
static void geometry_factor(geometry *g)
{
    int i, j, k;
    for (i = 0; i < g->d; ++i) {
        for (j = 0; j <= i; ++j) {
            double a = g->cov[i][j];
            for (k = 0; k < j; ++k) a -= g->lower[i][k]*g->lower[j][k];
            if (i == j) {
                CHECK(a > 0);
                g->lower[i][j] = sqrt(a);
            } else g->lower[i][j] = a/g->lower[j][j];
        }
    }
}

static void geometry_propose(geometry *g, const double *parent, double *child)
{
    double z[MAX_DIM], norm = 0, scale = g->sigma;
    int i, j;
    for (i = 0; i < g->d; i += 2) {
        double r = sqrt(-2*log(1-uniform(g->rng)));
        double a = 6.283185307179586*uniform(g->rng);
        z[i] = r*cos(a);
        z[i+1] = r*sin(a);
    }
    for (i = 0; i < g->d; ++i) {
        double y = g->lower[i][i]*z[i];
        if (g->mode >= DIRECTION)
            for (j = 0; j < i; ++j) y += g->lower[i][j]*z[j];
        child[i] = y;
        norm += y*y;
    }
    if (g->mode == DIRECTION && norm > 0) scale *= sqrt(g->d/norm);
    for (i = 0; i < g->d; ++i) {
        g->parent[i] = parent[i];
        child[i] = parent[i] + scale*child[i];
    }
    ++g->attempts;
}

static void geometry_score(geometry *g, const double *x, int success)
{
    int i, j, d = g->d;
    if (success) ++g->accepted;
    if (success && g->mode != ISOTROPIC) {
        double c = 2.0/(d+2), rate = 2.0/(d*d+6), trace = 0;
        double weight = sqrt(c*(2-c))/g->sigma;
        for (i = 0; i < d; ++i) {
            g->path[i] = (1-c)*g->path[i] + weight*(x[i]-g->parent[i]);
            trace += g->path[i]*g->path[i];
        }
        /* Keep trace D so that sigma alone controls the RMS length.
         * A small identity mixture preserves rank on narrow valleys. */
        weight = (1-1e-10)*d/((1-rate)*d + rate*trace);
        for (i = 0; i < d; ++i) {
            for (j = g->mode == DIAGONAL ? i : 0; j <= i; ++j)
                g->cov[i][j] = weight*((1-rate)*g->cov[i][j] +
                                       rate*g->path[i]*g->path[j]);
            g->cov[i][i] += 1e-10;
        }
        if (g->accepted % d == 0) geometry_factor(g);
    }
    if (g->mode == SCHEDULED)
        g->sigma = 0.1*exp(-log(10.0)*g->attempts/20000);
    else
        g->sigma *= exp((success-0.2)/(1+0.5*d));
    g->sigma = fmax(1e-14, fmin(1.0, g->sigma));
}

static void geometry_report(const geometry *g)
{
    int i, j;
    double diag = 0, off = 0, trace = 0;
    for (i = 0; i < g->d; ++i) {
        trace += g->cov[i][i];
        diag += g->cov[i][i]*g->cov[i][i];
        for (j = 0; j < i; ++j) off += 2*g->cov[i][j]*g->cov[i][j];
    }
    CHECK(fabs(trace-g->d) < 1e-7);
    printf("%d,%d,%.17g,%.17g,%.17g,", g->attempts, g->accepted, g->sigma,
           trace*trace/(diag+off), off/(diag+off));
}

static void geometry_contract(void)
{
    int mode, i, j, k;
    for (mode = ISOTROPIC; mode <= COVARIANCE; ++mode) {
        geometry g = {0};
        double origin[4] = {0}, x[4], norm = 0;
        geometry_init(&g, 4, mode, 80);
        for (i = 0; i < 4; ++i) {
            double step[] = {g.sigma, -g.sigma, 0, 0};
            geometry_score(&g, step, 1);
        }
        CHECK(g.sigma > 0.1);
        CHECK(mode == ISOTROPIC ? g.cov[0][0] == 1 : g.cov[0][0] > g.cov[2][2]);
        CHECK(mode >= DIRECTION ? g.cov[1][0] < 0 : g.cov[1][0] == 0);
        for (i = 0; i < 4; ++i) {
            for (j = 0; j <= i; ++j) {
                double value = 0;
                for (k = 0; k <= j; ++k) value += g.lower[i][k]*g.lower[j][k];
                CHECK(fabs(value-g.cov[i][j]) < 1e-12);
            }
        }
        geometry_propose(&g, origin, x);
        for (i = 0; i < 4; ++i) norm += x[i]*x[i];
        if (mode == DIRECTION) CHECK(fabs(norm-4*g.sigma*g.sigma) < 1e-12);
        for (i = 0; i < 20; ++i) geometry_score(&g, x, 0);
        CHECK(g.sigma < 0.1 && g.accepted == 4);
        ga_mt19937_destroy(g.rng);
    }
}
