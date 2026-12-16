/*
 * iris_mvff_benchmark.c
 *
 * Parameter-free C99 benchmark comparing the Iris Direct-Sheath
 * Multivector Field Functional (MV-FF) against standard Restricted
 * Kohn-Sham LDA (Slater exchange + VWN5 correlation) and Restricted
 * Hartree-Fock (RHF) on four canonical electronic-structure tests:
 *
 *   1. H2+ dissociation (self-interaction error)
 *   2. H2  dissociation (dynamic + static covalent correlation)
 *   3. He2 van der Waals curve (first-principles Maxwell dispersion)
 *   4. LiH polar bond breaking & permanent dipole avoided crossing
 *
 * Build (C99):
 *   gcc -std=c99 -O3 -Wall -Wextra -pedantic \
 *       iris_mvff_benchmark.c -lm -o iris_mvff_benchmark
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_BF 44
#define HA_TO_KCAL 627.509474
#define HA_TO_KELVIN 315775.0248
#define AU_TO_DEBYE 2.541746473

typedef struct {
    double alpha;
    double x;
    double y;
    double z;
    int lx;
    int ly;
    int lz;
    double norm;
} BasisFunc;

typedef struct {
    int nbf;
    BasisFunc bf[MAX_BF];
    double S[MAX_BF * MAX_BF];
    double T[MAX_BF * MAX_BF];
    double V[MAX_BF * MAX_BF];
    double H[MAX_BF * MAX_BF];
    double *eri;
} MolSystem;

typedef struct {
    int npts;
    double *x;
    double *y;
    double *z;
    double *w;
} DiatomGrid;

typedef struct {
    int n1;
    int n2;
    double w1[64];
    double f1[64];
    double w2[64];
    double f2[64];
    double alpha1_0;
    double alpha2_0;
    double C6;
    double C8;
    double C10;
    double sigma;
} AtomMultipoleResponse;

static double double_fact(int n)
{
    double r;
    int k;

    r = 1.0;
    k = n;
    while (k > 1) {
        r = r * (double)k;
        k = k - 2;
    }
    return r;
}

static double bf_norm(double alpha, int lx, int ly, int lz)
{
    double pref;
    double num;
    double den;
    double res;

    pref = pow(2.0 * alpha / M_PI, 0.75);
    num = pow(4.0 * alpha, 0.5 * (double)(lx + ly + lz));
    den = sqrt(
        double_fact(2 * lx - 1)
        * double_fact(2 * ly - 1)
        * double_fact(2 * lz - 1)
    );
    res = pref * num / den;
    return res;
}

static double boys_small(int m, double T)
{
    double sum;
    double term;
    double tol;
    int k;

    sum = 0.0;
    term = 1.0;
    tol = 1.0e-16;
    k = 0;
    while (k < 60) {
        double add;
        add = term / (double)(2 * m + 2 * k + 1);
        sum = sum + add;
        if (fabs(add) < tol * fabs(sum)) {
            k = 60;
        } else {
            term = term * (-T) / (double)(k + 1);
            k = k + 1;
        }
    }
    return sum;
}

static double boys_large(int m, double T)
{
    double val;
    double e_neg;
    int k;

    val = 0.5 * sqrt(M_PI / T) * erf(sqrt(T));
    e_neg = exp(-T);
    k = 0;
    while (k < m) {
        val = ((double)(2 * k + 1) * val - e_neg) / (2.0 * T);
        k = k + 1;
    }
    return val;
}

static double boys(int m, double T)
{
    double res;

    if (T < 1.0e-12) {
        res = 1.0 / (double)(2 * m + 1);
    } else if (T < 12.0) {
        res = boys_small(m, T);
    } else {
        res = boys_large(m, T);
    }
    return res;
}

static double ov1d_rec(
    int l1,
    int l2,
    double PA,
    double PB,
    double g
)
{
    double E[6][6];
    int i;
    int j;

    i = 0;
    while (i <= l1) {
        j = 0;
        while (j <= l2) {
            E[i][j] = 0.0;
            j = j + 1;
        }
        i = i + 1;
    }
    E[0][0] = 1.0;
    i = 1;
    while (i <= l1) {
        double v;
        v = PA * E[i - 1][0];
        if (i >= 2) {
            v = v + (double)(i - 1) / (2.0 * g) * E[i - 2][0];
        }
        E[i][0] = v;
        i = i + 1;
    }
    j = 1;
    while (j <= l2) {
        i = 0;
        while (i <= l1) {
            double v;
            v = PB * E[i][j - 1];
            if (i >= 1) {
                v = v + (double)i / (2.0 * g) * E[i - 1][j - 1];
            }
            if (j >= 2) {
                v = v + (double)(j - 1) / (2.0 * g) * E[i][j - 2];
            }
            E[i][j] = v;
            i = i + 1;
        }
        j = j + 1;
    }
    return E[l1][l2];
}

static double ov1d(int l1, int l2, double PA, double PB, double g)
{
    double res;

    if (l1 < 0 || l2 < 0) {
        res = 0.0;
    } else {
        res = ov1d_rec(l1, l2, PA, PB, g);
    }
    return res;
}

static double overlap_raw(
    double a,
    const double A[3],
    const int la[3],
    double b,
    const double B[3],
    const int lb[3]
)
{
    double g;
    double rab2;
    double P[3];
    double pre;
    double ox;
    double oy;
    double oz;
    int d;

    g = a + b;
    rab2 = 0.0;
    d = 0;
    while (d < 3) {
        double diff;
        diff = A[d] - B[d];
        rab2 = rab2 + diff * diff;
        P[d] = (a * A[d] + b * B[d]) / g;
        d = d + 1;
    }
    pre = exp(-a * b * rab2 / g) * pow(M_PI / g, 1.5);
    ox = ov1d(la[0], lb[0], P[0] - A[0], P[0] - B[0], g);
    oy = ov1d(la[1], lb[1], P[1] - A[1], P[1] - B[1], g);
    oz = ov1d(la[2], lb[2], P[2] - A[2], P[2] - B[2], g);
    return pre * ox * oy * oz;
}

static double overlap_bf(const BasisFunc *A, const BasisFunc *B)
{
    double cA[3];
    double cB[3];
    int lA[3];
    int lB[3];
    double val;

    cA[0] = A->x;
    cA[1] = A->y;
    cA[2] = A->z;
    cB[0] = B->x;
    cB[1] = B->y;
    cB[2] = B->z;
    lA[0] = A->lx;
    lA[1] = A->ly;
    lA[2] = A->lz;
    lB[0] = B->lx;
    lB[1] = B->ly;
    lB[2] = B->lz;
    val = A->norm * B->norm
        * overlap_raw(A->alpha, cA, lA, B->alpha, cB, lB);
    return val;
}

static double kinetic_bf(const BasisFunc *A, const BasisFunc *B)
{
    double cA[3];
    double cB[3];
    int lA[3];
    int lB[3];
    double b;
    double t;
    int d;

    cA[0] = A->x;
    cA[1] = A->y;
    cA[2] = A->z;
    cB[0] = B->x;
    cB[1] = B->y;
    cB[2] = B->z;
    lA[0] = A->lx;
    lA[1] = A->ly;
    lA[2] = A->lz;
    lB[0] = B->lx;
    lB[1] = B->ly;
    lB[2] = B->lz;
    b = B->alpha;
    t = b * (double)(2 * (lB[0] + lB[1] + lB[2]) + 3)
        * overlap_raw(A->alpha, cA, lA, b, cB, lB);
    d = 0;
    while (d < 3) {
        int lp[3];
        lp[0] = lB[0];
        lp[1] = lB[1];
        lp[2] = lB[2];
        lp[d] = lB[d] + 2;
        t = t - 2.0 * b * b
            * overlap_raw(A->alpha, cA, lA, b, cB, lp);
        if (lB[d] >= 2) {
            lp[d] = lB[d] - 2;
            t = t - 0.5 * (double)(lB[d] * (lB[d] - 1))
                * overlap_raw(A->alpha, cA, lA, b, cB, lp);
        }
        d = d + 1;
    }
    return A->norm * B->norm * t;
}

static double dipole_z_bf(const BasisFunc *A, const BasisFunc *B)
{
    double cA[3];
    double cB[3];
    int lA[3];
    int lB[3];
    int lBp[3];
    double v1;
    double v2;

    cA[0] = A->x;
    cA[1] = A->y;
    cA[2] = A->z;
    cB[0] = B->x;
    cB[1] = B->y;
    cB[2] = B->z;
    lA[0] = A->lx;
    lA[1] = A->ly;
    lA[2] = A->lz;
    lB[0] = B->lx;
    lB[1] = B->ly;
    lB[2] = B->lz;
    lBp[0] = lB[0];
    lBp[1] = lB[1];
    lBp[2] = lB[2] + 1;
    v1 = overlap_raw(A->alpha, cA, lA, B->alpha, cB, lBp);
    v2 = B->z * overlap_raw(A->alpha, cA, lA, B->alpha, cB, lB);
    return A->norm * B->norm * (v1 + v2);
}

static double moment2_origin_bf(
    const BasisFunc *A,
    const BasisFunc *B,
    int axis
)
{
    double cA[3];
    double cB[3];
    int lA[3];
    int lB[3];
    double val;

    cA[0] = A->x;
    cA[1] = A->y;
    cA[2] = A->z;
    cB[0] = B->x;
    cB[1] = B->y;
    cB[2] = B->z;
    lA[0] = A->lx;
    lA[1] = A->ly;
    lA[2] = A->lz;
    lB[0] = B->lx;
    lB[1] = B->ly;
    lB[2] = B->lz;
    lB[axis] = lB[axis] + 2;
    val = A->norm * B->norm
        * overlap_raw(A->alpha, cA, lA, B->alpha, cB, lB);
    return val;
}

static double quad_zz_origin_bf(const BasisFunc *A, const BasisFunc *B)
{
    double x2;
    double y2;
    double z2;

    x2 = moment2_origin_bf(A, B, 0);
    y2 = moment2_origin_bf(A, B, 1);
    z2 = moment2_origin_bf(A, B, 2);
    return z2 - 0.5 * (x2 + y2);
}

static double r2_origin_bf(const BasisFunc *A, const BasisFunc *B)
{
    double x2;
    double y2;
    double z2;

    x2 = moment2_origin_bf(A, B, 0);
    y2 = moment2_origin_bf(A, B, 1);
    z2 = moment2_origin_bf(A, B, 2);
    return x2 + y2 + z2;
}

typedef struct {
    double g;
    double PA[3];
    double PB[3];
    double PC[3];
    double pre;
    double T;
} NucCtx;

static double nuc_vrr(
    const NucCtx *ctx,
    const int la[3],
    const int lb[3],
    int m
);

static double nuc_vrr_step(
    const NucCtx *ctx,
    const int la[3],
    const int lb[3],
    int d,
    int on_a,
    int m
)
{
    int na[3];
    int nb[3];
    double val;
    double shift;

    na[0] = la[0];
    na[1] = la[1];
    na[2] = la[2];
    nb[0] = lb[0];
    nb[1] = lb[1];
    nb[2] = lb[2];
    if (on_a) {
        na[d] = na[d] - 1;
        shift = ctx->PA[d];
    } else {
        nb[d] = nb[d] - 1;
        shift = ctx->PB[d];
    }
    val = shift * nuc_vrr(ctx, na, nb, m)
        - ctx->PC[d] * nuc_vrr(ctx, na, nb, m + 1);
    if (na[d] > 0) {
        na[d] = na[d] - 1;
        val = val + (double)(na[d] + 1) / (2.0 * ctx->g)
            * (nuc_vrr(ctx, na, nb, m) - nuc_vrr(ctx, na, nb, m + 1));
        na[d] = na[d] + 1;
    }
    if (nb[d] > 0) {
        nb[d] = nb[d] - 1;
        val = val + (double)(nb[d] + 1) / (2.0 * ctx->g)
            * (nuc_vrr(ctx, na, nb, m) - nuc_vrr(ctx, na, nb, m + 1));
    }
    return val;
}

static double nuc_vrr(
    const NucCtx *ctx,
    const int la[3],
    const int lb[3],
    int m
)
{
    double res;
    int d;
    int found;

    found = 0;
    res = 0.0;
    d = 0;
    while (d < 3 && !found) {
        if (la[d] > 0) {
            res = nuc_vrr_step(ctx, la, lb, d, 1, m);
            found = 1;
        } else if (lb[d] > 0) {
            res = nuc_vrr_step(ctx, la, lb, d, 0, m);
            found = 1;
        }
        d = d + 1;
    }
    if (!found) {
        res = ctx->pre * boys(m, ctx->T);
    }
    return res;
}

static double nuc_bf(
    const BasisFunc *A,
    const BasisFunc *B,
    double cx,
    double cy,
    double cz,
    double Z
)
{
    NucCtx ctx;
    double cA[3];
    double cB[3];
    double cC[3];
    int lA[3];
    int lB[3];
    double rab2;
    double rpc2;
    int d;
    double val;

    cA[0] = A->x;
    cA[1] = A->y;
    cA[2] = A->z;
    cB[0] = B->x;
    cB[1] = B->y;
    cB[2] = B->z;
    cC[0] = cx;
    cC[1] = cy;
    cC[2] = cz;
    lA[0] = A->lx;
    lA[1] = A->ly;
    lA[2] = A->lz;
    lB[0] = B->lx;
    lB[1] = B->ly;
    lB[2] = B->lz;
    ctx.g = A->alpha + B->alpha;
    rab2 = 0.0;
    rpc2 = 0.0;
    d = 0;
    while (d < 3) {
        double p;
        double diff;
        p = (A->alpha * cA[d] + B->alpha * cB[d]) / ctx.g;
        diff = cA[d] - cB[d];
        rab2 = rab2 + diff * diff;
        ctx.PA[d] = p - cA[d];
        ctx.PB[d] = p - cB[d];
        ctx.PC[d] = p - cC[d];
        rpc2 = rpc2 + ctx.PC[d] * ctx.PC[d];
        d = d + 1;
    }
    ctx.T = ctx.g * rpc2;
    ctx.pre = (2.0 * M_PI / ctx.g)
        * exp(-A->alpha * B->alpha * rab2 / ctx.g);
    val = -Z * A->norm * B->norm * nuc_vrr(&ctx, lA, lB, 0);
    return val;
}

typedef struct {
    double p;
    double q;
    double pq;
    double PA[3];
    double PB[3];
    double WP[3];
    double QC[3];
    double QD[3];
    double WQ[3];
    double pre;
    double T;
} EriCtx;

static double eri_vrr(
    const EriCtx *ctx,
    const int la[3],
    const int lb[3],
    const int lc[3],
    const int ld[3],
    int m
);

static double eri_step_bra(
    const EriCtx *ctx,
    const int la[3],
    const int lb[3],
    const int lc[3],
    const int ld[3],
    int d,
    int on_a,
    int m
)
{
    int na[3];
    int nb[3];
    int nc[3];
    int nd[3];
    double val;
    double sh;
    double r;

    memcpy(na, la, sizeof(na));
    memcpy(nb, lb, sizeof(nb));
    memcpy(nc, lc, sizeof(nc));
    memcpy(nd, ld, sizeof(nd));
    if (on_a) {
        na[d] = na[d] - 1;
        sh = ctx->PA[d];
    } else {
        nb[d] = nb[d] - 1;
        sh = ctx->PB[d];
    }
    r = ctx->q / ctx->pq;
    val = sh * eri_vrr(ctx, na, nb, nc, nd, m)
        + ctx->WP[d] * eri_vrr(ctx, na, nb, nc, nd, m + 1);
    if (na[d] > 0) {
        na[d] = na[d] - 1;
        val = val + (double)(na[d] + 1) / (2.0 * ctx->p)
            * (eri_vrr(ctx, na, nb, nc, nd, m)
               - r * eri_vrr(ctx, na, nb, nc, nd, m + 1));
        na[d] = na[d] + 1;
    }
    if (nb[d] > 0) {
        nb[d] = nb[d] - 1;
        val = val + (double)(nb[d] + 1) / (2.0 * ctx->p)
            * (eri_vrr(ctx, na, nb, nc, nd, m)
               - r * eri_vrr(ctx, na, nb, nc, nd, m + 1));
        nb[d] = nb[d] + 1;
    }
    if (nc[d] > 0) {
        nc[d] = nc[d] - 1;
        val = val + (double)(nc[d] + 1) / (2.0 * ctx->pq)
            * eri_vrr(ctx, na, nb, nc, nd, m + 1);
        nc[d] = nc[d] + 1;
    }
    if (nd[d] > 0) {
        nd[d] = nd[d] - 1;
        val = val + (double)(nd[d] + 1) / (2.0 * ctx->pq)
            * eri_vrr(ctx, na, nb, nc, nd, m + 1);
    }
    return val;
}

static double eri_step_ket(
    const EriCtx *ctx,
    const int la[3],
    const int lb[3],
    const int lc[3],
    const int ld[3],
    int d,
    int on_c,
    int m
)
{
    int na[3];
    int nb[3];
    int nc[3];
    int nd[3];
    double val;
    double sh;
    double r;

    memcpy(na, la, sizeof(na));
    memcpy(nb, lb, sizeof(nb));
    memcpy(nc, lc, sizeof(nc));
    memcpy(nd, ld, sizeof(nd));
    if (on_c) {
        nc[d] = nc[d] - 1;
        sh = ctx->QC[d];
    } else {
        nd[d] = nd[d] - 1;
        sh = ctx->QD[d];
    }
    r = ctx->p / ctx->pq;
    val = sh * eri_vrr(ctx, na, nb, nc, nd, m)
        + ctx->WQ[d] * eri_vrr(ctx, na, nb, nc, nd, m + 1);
    if (nc[d] > 0) {
        nc[d] = nc[d] - 1;
        val = val + (double)(nc[d] + 1) / (2.0 * ctx->q)
            * (eri_vrr(ctx, na, nb, nc, nd, m)
               - r * eri_vrr(ctx, na, nb, nc, nd, m + 1));
        nc[d] = nc[d] + 1;
    }
    if (nd[d] > 0) {
        nd[d] = nd[d] - 1;
        val = val + (double)(nd[d] + 1) / (2.0 * ctx->q)
            * (eri_vrr(ctx, na, nb, nc, nd, m)
               - r * eri_vrr(ctx, na, nb, nc, nd, m + 1));
        nd[d] = nd[d] + 1;
    }
    if (na[d] > 0) {
        na[d] = na[d] - 1;
        val = val + (double)(na[d] + 1) / (2.0 * ctx->pq)
            * eri_vrr(ctx, na, nb, nc, nd, m + 1);
        na[d] = na[d] + 1;
    }
    if (nb[d] > 0) {
        nb[d] = nb[d] - 1;
        val = val + (double)(nb[d] + 1) / (2.0 * ctx->pq)
            * eri_vrr(ctx, na, nb, nc, nd, m + 1);
    }
    return val;
}

static double eri_vrr(
    const EriCtx *ctx,
    const int la[3],
    const int lb[3],
    const int lc[3],
    const int ld[3],
    int m
)
{
    double res;
    int d;
    int found;

    found = 0;
    res = 0.0;
    d = 0;
    while (d < 3 && !found) {
        if (la[d] > 0) {
            res = eri_step_bra(ctx, la, lb, lc, ld, d, 1, m);
            found = 1;
        } else if (lb[d] > 0) {
            res = eri_step_bra(ctx, la, lb, lc, ld, d, 0, m);
            found = 1;
        } else if (lc[d] > 0) {
            res = eri_step_ket(ctx, la, lb, lc, ld, d, 1, m);
            found = 1;
        } else if (ld[d] > 0) {
            res = eri_step_ket(ctx, la, lb, lc, ld, d, 0, m);
            found = 1;
        }
        d = d + 1;
    }
    if (!found) {
        res = ctx->pre * boys(m, ctx->T);
    }
    return res;
}

static double eri_bf(
    const BasisFunc *A,
    const BasisFunc *B,
    const BasisFunc *C,
    const BasisFunc *D
)
{
    EriCtx ctx;
    double cA[3];
    double cB[3];
    double cC[3];
    double cD[3];
    int lA[3];
    int lB[3];
    int lC[3];
    int lD[3];
    double rab2;
    double rcd2;
    double rpq2;
    int d;
    double val;

    cA[0] = A->x;
    cA[1] = A->y;
    cA[2] = A->z;
    cB[0] = B->x;
    cB[1] = B->y;
    cB[2] = B->z;
    cC[0] = C->x;
    cC[1] = C->y;
    cC[2] = C->z;
    cD[0] = D->x;
    cD[1] = D->y;
    cD[2] = D->z;
    lA[0] = A->lx;
    lA[1] = A->ly;
    lA[2] = A->lz;
    lB[0] = B->lx;
    lB[1] = B->ly;
    lB[2] = B->lz;
    lC[0] = C->lx;
    lC[1] = C->ly;
    lC[2] = C->lz;
    lD[0] = D->lx;
    lD[1] = D->ly;
    lD[2] = D->lz;
    ctx.p = A->alpha + B->alpha;
    ctx.q = C->alpha + D->alpha;
    ctx.pq = ctx.p + ctx.q;
    rab2 = 0.0;
    rcd2 = 0.0;
    rpq2 = 0.0;
    d = 0;
    while (d < 3) {
        double P;
        double Q;
        double W;
        double d1;
        double d2;
        double d3;
        P = (A->alpha * cA[d] + B->alpha * cB[d]) / ctx.p;
        Q = (C->alpha * cC[d] + D->alpha * cD[d]) / ctx.q;
        W = (ctx.p * P + ctx.q * Q) / ctx.pq;
        ctx.PA[d] = P - cA[d];
        ctx.PB[d] = P - cB[d];
        ctx.WP[d] = W - P;
        ctx.QC[d] = Q - cC[d];
        ctx.QD[d] = Q - cD[d];
        ctx.WQ[d] = W - Q;
        d1 = cA[d] - cB[d];
        d2 = cC[d] - cD[d];
        d3 = P - Q;
        rab2 = rab2 + d1 * d1;
        rcd2 = rcd2 + d2 * d2;
        rpq2 = rpq2 + d3 * d3;
        d = d + 1;
    }
    ctx.T = (ctx.p * ctx.q / ctx.pq) * rpq2;
    ctx.pre = (2.0 * pow(M_PI, 2.5) / (ctx.p * ctx.q * sqrt(ctx.pq)))
        * exp(-A->alpha * B->alpha * rab2 / ctx.p
              - C->alpha * D->alpha * rcd2 / ctx.q);
    val = A->norm * B->norm * C->norm * D->norm
        * eri_vrr(&ctx, lA, lB, lC, lD, 0);
    return val;
}

static void jacobi_rotate(
    int n,
    double *A,
    double *V,
    int p,
    int q
)
{
    double apq;
    double app;
    double aqq;
    double tau;
    double t;
    double c;
    double s;
    int r;

    apq = A[p * n + q];
    app = A[p * n + p];
    aqq = A[q * n + q];
    tau = (aqq - app) / (2.0 * apq);
    if (tau >= 0.0) {
        t = 1.0 / (tau + sqrt(1.0 + tau * tau));
    } else {
        t = -1.0 / (-tau + sqrt(1.0 + tau * tau));
    }
    c = 1.0 / sqrt(1.0 + t * t);
    s = t * c;
    A[p * n + p] = app - t * apq;
    A[q * n + q] = aqq + t * apq;
    A[p * n + q] = 0.0;
    A[q * n + p] = 0.0;
    r = 0;
    while (r < n) {
        double vrp;
        double vrq;
        if (r != p && r != q) {
            double arp;
            double arq;
            arp = A[r * n + p];
            arq = A[r * n + q];
            A[r * n + p] = c * arp - s * arq;
            A[p * n + r] = A[r * n + p];
            A[r * n + q] = s * arp + c * arq;
            A[q * n + r] = A[r * n + q];
        }
        vrp = V[r * n + p];
        vrq = V[r * n + q];
        V[r * n + p] = c * vrp - s * vrq;
        V[r * n + q] = s * vrp + c * vrq;
        r = r + 1;
    }
}

static void sort_eigenpairs(int n, double *w, double *V)
{
    int i;

    i = 0;
    while (i < n) {
        int best;
        int j;
        best = i;
        j = i + 1;
        while (j < n) {
            if (w[j] < w[best]) {
                best = j;
            }
            j = j + 1;
        }
        if (best != i) {
            double tmp;
            int r;
            tmp = w[i];
            w[i] = w[best];
            w[best] = tmp;
            r = 0;
            while (r < n) {
                tmp = V[r * n + i];
                V[r * n + i] = V[r * n + best];
                V[r * n + best] = tmp;
                r = r + 1;
            }
        }
        i = i + 1;
    }
}

static double jacobi_offdiag_norm(int n, const double *A)
{
    double off;
    int p;

    off = 0.0;
    p = 0;
    while (p < n) {
        int q;
        q = p + 1;
        while (q < n) {
            double v;
            v = A[p * n + q];
            off = off + v * v;
            q = q + 1;
        }
        p = p + 1;
    }
    return off;
}

static void jacobi_eigen(
    int n,
    const double *A_in,
    double *w,
    double *V
)
{
    double *A;
    size_t bytes;
    int i;
    int sweep;
    int done;

    bytes = (size_t)n * (size_t)n * sizeof(double);
    A = (double *)malloc(bytes);
    memcpy(A, A_in, bytes);
    memset(V, 0, bytes);
    i = 0;
    while (i < n) {
        V[i * n + i] = 1.0;
        i = i + 1;
    }
    sweep = 0;
    done = 0;
    while (sweep < 100 && !done) {
        if (jacobi_offdiag_norm(n, A) < 1.0e-26) {
            done = 1;
        } else {
            int p;
            p = 0;
            while (p < n) {
                int q;
                q = p + 1;
                while (q < n) {
                    if (fabs(A[p * n + q]) >= 1.0e-15) {
                        jacobi_rotate(n, A, V, p, q);
                    }
                    q = q + 1;
                }
                p = p + 1;
            }
            sweep = sweep + 1;
        }
    }
    i = 0;
    while (i < n) {
        w[i] = A[i * n + i];
        i = i + 1;
    }
    free(A);
    sort_eigenpairs(n, w, V);
}

static void matmul_nn(
    int n,
    const double *A,
    const double *B,
    double *C
)
{
    int i;

    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            double s;
            int k;
            s = 0.0;
            k = 0;
            while (k < n) {
                s = s + A[i * n + k] * B[k * n + j];
                k = k + 1;
            }
            C[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
}

static void solve_gen_eigen(
    int n,
    const double *F,
    const double *S,
    double *w,
    double *C
)
{
    double sw[MAX_BF];
    double U[MAX_BF * MAX_BF];
    double X[MAX_BF * MAX_BF];
    double Xt[MAX_BF * MAX_BF];
    double T1[MAX_BF * MAX_BF];
    double Fp[MAX_BF * MAX_BF];
    double Cp[MAX_BF * MAX_BF];
    int i;

    jacobi_eigen(n, S, sw, U);
    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            double inv_s;
            if (sw[j] > 1.0e-12) {
                inv_s = 1.0 / sqrt(sw[j]);
            } else {
                inv_s = 0.0;
            }
            X[i * n + j] = U[i * n + j] * inv_s;
            Xt[j * n + i] = X[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }
    matmul_nn(n, Xt, F, T1);
    matmul_nn(n, T1, X, Fp);
    jacobi_eigen(n, Fp, w, Cp);
    matmul_nn(n, X, Cp, C);
}

static void gauss_legendre(int n, double *x, double *w)
{
    int m;
    int i;

    m = (n + 1) / 2;
    i = 0;
    while (i < m) {
        double z;
        double z1;
        double pp;
        int iter;
        z = cos(M_PI * ((double)i + 0.75) / ((double)n + 0.5));
        z1 = z + 1.0;
        pp = 1.0;
        iter = 0;
        while (fabs(z - z1) > 1.0e-15 && iter < 40) {
            double p1;
            double p2;
            int j;
            p1 = 1.0;
            p2 = 0.0;
            j = 1;
            while (j <= n) {
                double p3;
                p3 = p2;
                p2 = p1;
                p1 = ((double)(2 * j - 1) * z * p2
                      - (double)(j - 1) * p3) / (double)j;
                j = j + 1;
            }
            pp = (double)n * (z * p1 - p2) / (z * z - 1.0);
            z1 = z;
            z = z1 - p1 / pp;
            iter = iter + 1;
        }
        x[i] = -z;
        x[n - 1 - i] = z;
        w[i] = 2.0 / ((1.0 - z * z) * pp * pp);
        w[n - 1 - i] = w[i];
        i = i + 1;
    }
}

static void lda_xc_unpol(double rho, double *exc, double *vxc)
{
    double cx;
    double r13;
    double ex;
    double vx;
    double rs;
    double x;
    double A;
    double x0;
    double b;
    double c;
    double Q;
    double Xx;
    double X0;
    double ec;
    double dedx;
    double vc;

    if (rho < 1.0e-18) {
        *exc = 0.0;
        *vxc = 0.0;
    } else {
        cx = -0.75 * pow(3.0 / M_PI, 1.0 / 3.0);
        r13 = pow(rho, 1.0 / 3.0);
        ex = cx * r13;
        vx = (4.0 / 3.0) * ex;
        rs = pow(3.0 / (4.0 * M_PI * rho), 1.0 / 3.0);
        x = sqrt(rs);
        A = 0.0310907;
        x0 = -0.10498;
        b = 3.72744;
        c = 12.9352;
        Q = sqrt(4.0 * c - b * b);
        Xx = x * x + b * x + c;
        X0 = x0 * x0 + b * x0 + c;
        ec = A * (
            log(x * x / Xx)
            + (2.0 * b / Q) * atan(Q / (2.0 * x + b))
            - (b * x0 / X0) * (
                log((x - x0) * (x - x0) / Xx)
                + (2.0 * (b + 2.0 * x0) / Q)
                  * atan(Q / (2.0 * x + b))
            )
        );
        dedx = A * (
            2.0 / x
            - (2.0 * x + b) / Xx
            - 4.0 * b / (Q * Q + (2.0 * x + b) * (2.0 * x + b))
            - (b * x0 / X0) * (
                2.0 / (x - x0)
                - (2.0 * x + b) / Xx
                - 4.0 * (b + 2.0 * x0)
                  / (Q * Q + (2.0 * x + b) * (2.0 * x + b))
            )
        );
        vc = ec - (x / 6.0) * dedx;
        *exc = ex + ec;
        *vxc = vx + vc;
    }
}

static double eval_bf(
    const BasisFunc *B,
    double x,
    double y,
    double z
)
{
    double dx;
    double dy;
    double dz;
    double r2;
    double val;

    dx = x - B->x;
    dy = y - B->y;
    dz = z - B->z;
    r2 = dx * dx + dy * dy + dz * dz;
    val = B->norm * exp(-B->alpha * r2);
    if (B->lx == 1) {
        val = val * dx;
    } else if (B->lx == 2) {
        val = val * dx * dx;
    }
    if (B->ly == 1) {
        val = val * dy;
    } else if (B->ly == 2) {
        val = val * dy * dy;
    }
    if (B->lz == 1) {
        val = val * dz;
    } else if (B->lz == 2) {
        val = val * dz * dz;
    }
    return val;
}

static double becke_step(double mu)
{
    double p;

    p = 1.5 * mu - 0.5 * mu * mu * mu;
    p = 1.5 * p - 0.5 * p * p * p;
    p = 1.5 * p - 0.5 * p * p * p;
    return 0.5 * (1.0 - p);
}

static void add_becke_ring(
    DiatomGrid *G,
    int *idx,
    double rcyl,
    double zp,
    double wb,
    int nphi
)
{
    int ip;

    ip = 0;
    while (ip < nphi) {
        double phi;
        int k;
        phi = (2.0 * M_PI * ((double)ip + 0.5)) / (double)nphi;
        k = *idx;
        G->x[k] = rcyl * cos(phi);
        G->y[k] = rcyl * sin(phi);
        G->z[k] = zp;
        G->w[k] = wb;
        *idx = k + 1;
        ip = ip + 1;
    }
}

static void build_becke_grid(
    double R,
    int nr,
    int nth,
    int nphi,
    DiatomGrid *G
)
{
    double xr[64];
    double wr[64];
    double xt[64];
    double wt[64];
    double zc[2];
    int ncenters;
    int idx;
    int c;

    gauss_legendre(nr, xr, wr);
    gauss_legendre(nth, xt, wt);
    if (R > 0.0) {
        ncenters = 2;
        zc[0] = -0.5 * R;
        zc[1] = 0.5 * R;
    } else {
        ncenters = 1;
        zc[0] = 0.0;
        zc[1] = 0.0;
    }
    G->npts = ncenters * nr * nth * nphi;
    G->x = (double *)malloc((size_t)G->npts * sizeof(double));
    G->y = (double *)malloc((size_t)G->npts * sizeof(double));
    G->z = (double *)malloc((size_t)G->npts * sizeof(double));
    G->w = (double *)malloc((size_t)G->npts * sizeof(double));
    idx = 0;
    c = 0;
    while (c < ncenters) {
        int i;
        i = 0;
        while (i < nr) {
            double rm;
            double om;
            double r;
            double dr_dx;
            int j;
            rm = 0.8;
            om = 1.0 - xr[i];
            r = rm * (1.0 + xr[i]) / om;
            dr_dx = 2.0 * rm / (om * om);
            j = 0;
            while (j < nth) {
                double ct;
                double st;
                double rcyl;
                double zp;
                double w_becke;
                double wb;
                ct = xt[j];
                st = sqrt(1.0 - ct * ct);
                rcyl = r * st;
                zp = zc[c] + r * ct;
                w_becke = 1.0;
                if (ncenters == 2) {
                    double rA;
                    double rB;
                    double mu;
                    rA = sqrt(
                        rcyl * rcyl + (zp - zc[0]) * (zp - zc[0])
                    );
                    rB = sqrt(
                        rcyl * rcyl + (zp - zc[1]) * (zp - zc[1])
                    );
                    if (c == 0) {
                        mu = (rA - rB) / R;
                    } else {
                        mu = (rB - rA) / R;
                    }
                    w_becke = becke_step(mu);
                }
                wb = w_becke * (2.0 * M_PI / (double)nphi)
                    * r * r * dr_dx * wr[i] * wt[j];
                add_becke_ring(G, &idx, rcyl, zp, wb, nphi);
                j = j + 1;
            }
            i = i + 1;
        }
        c = c + 1;
    }
}

static void free_grid(DiatomGrid *G)
{
    free(G->x);
    free(G->y);
    free(G->z);
    free(G->w);
}

static void fill_eri_symmetry(MolSystem *M)
{
    int n;
    int i;

    n = M->nbf;
    i = 0;
    while (i < n) {
        int j;
        j = i;
        while (j < n) {
            int ij;
            int k;
            ij = i * n + j;
            k = 0;
            while (k < n) {
                int l;
                l = k;
                while (l < n) {
                    int kl;
                    kl = k * n + l;
                    if (ij <= kl) {
                        double v;
                        size_t n2;
                        v = eri_bf(
                            &M->bf[i], &M->bf[j],
                            &M->bf[k], &M->bf[l]
                        );
                        n2 = (size_t)n * (size_t)n;
                        M->eri[((size_t)i * n + j) * n2
                               + (size_t)k * n + l] = v;
                        M->eri[((size_t)j * n + i) * n2
                               + (size_t)k * n + l] = v;
                        M->eri[((size_t)i * n + j) * n2
                               + (size_t)l * n + k] = v;
                        M->eri[((size_t)j * n + i) * n2
                               + (size_t)l * n + k] = v;
                        M->eri[((size_t)k * n + l) * n2
                               + (size_t)i * n + j] = v;
                        M->eri[((size_t)l * n + k) * n2
                               + (size_t)i * n + j] = v;
                        M->eri[((size_t)k * n + l) * n2
                               + (size_t)j * n + i] = v;
                        M->eri[((size_t)l * n + k) * n2
                               + (size_t)j * n + i] = v;
                    }
                    l = l + 1;
                }
                k = k + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void init_system(
    MolSystem *M,
    int nbf,
    const BasisFunc *bfs,
    double zA,
    double ZA,
    double zB,
    double ZB
)
{
    size_t n4;
    int i;

    M->nbf = nbf;
    i = 0;
    while (i < nbf) {
        M->bf[i] = bfs[i];
        i = i + 1;
    }
    n4 = (size_t)nbf * (size_t)nbf * (size_t)nbf * (size_t)nbf;
    M->eri = (double *)calloc(n4, sizeof(double));
    i = 0;
    while (i < nbf) {
        int j;
        j = i;
        while (j < nbf) {
            double s;
            double t;
            double v;
            s = overlap_bf(&bfs[i], &bfs[j]);
            t = kinetic_bf(&bfs[i], &bfs[j]);
            v = 0.0;
            if (ZA > 0.0) {
                v = v + nuc_bf(&bfs[i], &bfs[j], 0.0, 0.0, zA, ZA);
            }
            if (ZB > 0.0) {
                v = v + nuc_bf(&bfs[i], &bfs[j], 0.0, 0.0, zB, ZB);
            }
            M->S[i * nbf + j] = s;
            M->S[j * nbf + i] = s;
            M->T[i * nbf + j] = t;
            M->T[j * nbf + i] = t;
            M->V[i * nbf + j] = v;
            M->V[j * nbf + i] = v;
            M->H[i * nbf + j] = t + v;
            M->H[j * nbf + i] = t + v;
            j = j + 1;
        }
        i = i + 1;
    }
    fill_eri_symmetry(M);
}

static void free_system(MolSystem *M)
{
    free(M->eri);
}

static void build_rhf_fock(
    const MolSystem *M,
    const double *P,
    double *F
)
{
    int n;
    size_t n2;
    int i;

    n = M->nbf;
    n2 = (size_t)n * (size_t)n;
    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            double g;
            int k;
            g = 0.0;
            k = 0;
            while (k < n) {
                int l;
                l = 0;
                while (l < n) {
                    size_t idxJ;
                    size_t idxK;
                    idxJ = ((size_t)i * n + j) * n2
                        + (size_t)k * n + l;
                    idxK = ((size_t)i * n + l) * n2
                        + (size_t)k * n + j;
                    g = g + P[k * n + l]
                        * (M->eri[idxJ] - 0.5 * M->eri[idxK]);
                    l = l + 1;
                }
                k = k + 1;
            }
            F[i * n + j] = M->H[i * n + j] + g;
            j = j + 1;
        }
        i = i + 1;
    }
}

static double update_rhf_density(
    int n,
    int n_occ,
    int iter,
    double E_nuc,
    const double *H,
    const double *F,
    const double *C,
    double *P
)
{
    double E;
    int i;

    E = E_nuc;
    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            double pnew;
            int o;
            pnew = 0.0;
            o = 0;
            while (o < n_occ) {
                pnew = pnew + 2.0 * C[i * n + o] * C[j * n + o];
                o = o + 1;
            }
            if (iter > 0) {
                P[i * n + j] = 0.5 * P[i * n + j] + 0.5 * pnew;
            } else {
                P[i * n + j] = pnew;
            }
            E = E + 0.5 * pnew * (H[i * n + j] + F[i * n + j]);
            j = j + 1;
        }
        i = i + 1;
    }
    return E;
}

static double run_rhf(
    const MolSystem *M,
    int n_occ,
    double E_nuc,
    double *C_out,
    double *w_out
)
{
    int n;
    double P[MAX_BF * MAX_BF];
    double F[MAX_BF * MAX_BF];
    double C[MAX_BF * MAX_BF];
    double w[MAX_BF];
    double E;
    double E_old;
    int iter;
    int converged;

    n = M->nbf;
    memset(P, 0, sizeof(P));
    E = 0.0;
    E_old = 0.0;
    iter = 0;
    converged = 0;
    while (iter < 100 && !converged) {
        build_rhf_fock(M, P, F);
        solve_gen_eigen(n, F, M->S, w, C);
        E = update_rhf_density(
            n, n_occ, iter, E_nuc, M->H, F, C, P
        );
        if (iter > 2 && fabs(E - E_old) < 1.0e-11) {
            converged = 1;
        }
        E_old = E;
        iter = iter + 1;
    }
    if (C_out != NULL) {
        memcpy(C_out, C, (size_t)n * (size_t)n * sizeof(double));
    }
    if (w_out != NULL) {
        memcpy(w_out, w, (size_t)n * sizeof(double));
    }
    return E;
}

static void accum_lda_vxc(
    int n,
    int npts,
    const double *phi,
    const double *gw,
    const double *P,
    double *Vxc,
    double *E_xc
)
{
    int p;
    double exc_sum;

    exc_sum = 0.0;
    p = 0;
    while (p < npts) {
        const double *ph;
        double rho;
        int i;
        ph = &phi[(size_t)p * (size_t)n];
        rho = 0.0;
        i = 0;
        while (i < n) {
            double s;
            int j;
            s = 0.0;
            j = 0;
            while (j < n) {
                s = s + P[i * n + j] * ph[j];
                j = j + 1;
            }
            rho = rho + ph[i] * s;
            i = i + 1;
        }
        if (rho > 1.0e-15) {
            double exc;
            double vxc;
            double wv;
            lda_xc_unpol(rho, &exc, &vxc);
            exc_sum = exc_sum + gw[p] * rho * exc;
            wv = gw[p] * vxc;
            i = 0;
            while (i < n) {
                int j;
                j = i;
                while (j < n) {
                    Vxc[i * n + j] = Vxc[i * n + j]
                        + wv * ph[i] * ph[j];
                    j = j + 1;
                }
                i = i + 1;
            }
        }
        p = p + 1;
    }
    *E_xc = exc_sum;
}

static void build_jmat(const MolSystem *M, const double *P, double *J)
{
    int n;
    size_t n2;
    int i;

    n = M->nbf;
    n2 = (size_t)n * (size_t)n;
    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            double s;
            int k;
            s = 0.0;
            k = 0;
            while (k < n) {
                int l;
                l = 0;
                while (l < n) {
                    size_t idx;
                    idx = ((size_t)i * n + j) * n2
                        + (size_t)k * n + l;
                    s = s + P[k * n + l] * M->eri[idx];
                    l = l + 1;
                }
                k = k + 1;
            }
            J[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
}

static void eval_grid_basis(
    const MolSystem *M,
    const DiatomGrid *G,
    double *phi
)
{
    int n;
    int p;

    n = M->nbf;
    p = 0;
    while (p < G->npts) {
        int i;
        i = 0;
        while (i < n) {
            phi[(size_t)p * n + i] = eval_bf(
                &M->bf[i], G->x[p], G->y[p], G->z[p]
            );
            i = i + 1;
        }
        p = p + 1;
    }
}

static void assemble_ks_fock(
    int n,
    const double *H,
    const double *Jmat,
    double *Vxc,
    double *F
)
{
    int i;

    i = 0;
    while (i < n) {
        int j;
        j = i;
        while (j < n) {
            Vxc[j * n + i] = Vxc[i * n + j];
            F[i * n + j] = H[i * n + j]
                + Jmat[i * n + j] + Vxc[i * n + j];
            F[j * n + i] = F[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }
}

static double update_lda_density(
    int n,
    double n_elec,
    int iter,
    const double *H,
    const double *Jmat,
    const double *C,
    double *P
)
{
    double e1;
    double eJ;
    int i;

    e1 = 0.0;
    eJ = 0.0;
    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            double pnew;
            double rem;
            int o;
            pnew = 0.0;
            rem = n_elec;
            o = 0;
            while (rem > 1.0e-9 && o < n) {
                double occ;
                if (rem > 2.0) {
                    occ = 2.0;
                } else {
                    occ = rem;
                }
                pnew = pnew + occ * C[i * n + o] * C[j * n + o];
                rem = rem - occ;
                o = o + 1;
            }
            e1 = e1 + P[i * n + j] * H[i * n + j];
            eJ = eJ + 0.5 * P[i * n + j] * Jmat[i * n + j];
            if (iter > 0) {
                P[i * n + j] = 0.6 * P[i * n + j] + 0.4 * pnew;
            } else {
                P[i * n + j] = pnew;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return e1 + eJ;
}

static double run_ks_lda(
    const MolSystem *M,
    double n_elec,
    double R,
    double E_nuc
)
{
    int n;
    DiatomGrid G;
    double *phi;
    double P[MAX_BF * MAX_BF];
    double F[MAX_BF * MAX_BF];
    double C[MAX_BF * MAX_BF];
    double w[MAX_BF];
    double E;
    double E_old;
    int iter;
    int converged;

    n = M->nbf;
    build_becke_grid(R, 44, 22, 6, &G);
    phi = (double *)malloc(
        (size_t)G.npts * (size_t)n * sizeof(double)
    );
    eval_grid_basis(M, &G, phi);
    memset(P, 0, sizeof(P));
    E = 0.0;
    E_old = 0.0;
    iter = 0;
    converged = 0;
    while (iter < 80 && !converged) {
        double Jmat[MAX_BF * MAX_BF];
        double Vxc[MAX_BF * MAX_BF];
        double E_xc;
        double e1j;
        memset(Vxc, 0, sizeof(Vxc));
        E_xc = 0.0;
        build_jmat(M, P, Jmat);
        if (iter > 0) {
            accum_lda_vxc(n, G.npts, phi, G.w, P, Vxc, &E_xc);
        }
        assemble_ks_fock(n, M->H, Jmat, Vxc, F);
        solve_gen_eigen(n, F, M->S, w, C);
        e1j = update_lda_density(
            n, n_elec, iter, M->H, Jmat, C, P
        );
        if (iter > 0) {
            E = e1j + E_xc + E_nuc;
            if (iter > 4 && fabs(E - E_old) < 1.0e-9) {
                converged = 1;
            }
            E_old = E;
        }
        iter = iter + 1;
    }
    free(phi);
    free_grid(&G);
    return E;
}

static void transform_h_mo(
    const MolSystem *M,
    const double *C,
    int nmo,
    double *h_mo
)
{
    int n;
    double *tmp;
    int i;
    int p;

    n = M->nbf;
    tmp = (double *)calloc((size_t)n * (size_t)nmo, sizeof(double));
    i = 0;
    while (i < n) {
        p = 0;
        while (p < nmo) {
            double s;
            int j;
            s = 0.0;
            j = 0;
            while (j < n) {
                s = s + M->H[i * n + j] * C[j * n + p];
                j = j + 1;
            }
            tmp[i * nmo + p] = s;
            p = p + 1;
        }
        i = i + 1;
    }
    p = 0;
    while (p < nmo) {
        int q;
        q = 0;
        while (q < nmo) {
            double s;
            s = 0.0;
            i = 0;
            while (i < n) {
                s = s + C[i * n + p] * tmp[i * nmo + q];
                i = i + 1;
            }
            h_mo[p * nmo + q] = s;
            q = q + 1;
        }
        p = p + 1;
    }
    free(tmp);
}

static void transform_eri_q1(
    const MolSystem *M,
    const double *C,
    int nmo,
    double *t1
)
{
    int n;
    size_t n2;
    size_t m1;
    int i;

    n = M->nbf;
    n2 = (size_t)n * (size_t)n;
    m1 = (size_t)nmo;
    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            int k;
            k = 0;
            while (k < n) {
                size_t bao;
                size_t bt1;
                int s;
                bao = ((size_t)i * n + j) * n2 + (size_t)k * n;
                bt1 = ((size_t)i * n + j) * ((size_t)n * m1)
                    + (size_t)k * m1;
                s = 0;
                while (s < nmo) {
                    double sum;
                    int l;
                    sum = 0.0;
                    l = 0;
                    while (l < n) {
                        sum = sum + M->eri[bao + l] * C[l * n + s];
                        l = l + 1;
                    }
                    t1[bt1 + s] = sum;
                    s = s + 1;
                }
                k = k + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void transform_eri_q2(
    int n,
    const double *C,
    int nmo,
    const double *t1,
    double *t2
)
{
    size_t m1;
    size_t m2;
    int i;

    m1 = (size_t)nmo;
    m2 = m1 * m1;
    i = 0;
    while (i < n) {
        int j;
        j = 0;
        while (j < n) {
            size_t bt1;
            size_t bt2;
            int r;
            bt1 = ((size_t)i * n + j) * ((size_t)n * m1);
            bt2 = ((size_t)i * n + j) * m2;
            r = 0;
            while (r < nmo) {
                int s;
                s = 0;
                while (s < nmo) {
                    double sum;
                    int k;
                    sum = 0.0;
                    k = 0;
                    while (k < n) {
                        sum = sum
                            + t1[bt1 + (size_t)k * m1 + s]
                            * C[k * n + r];
                        k = k + 1;
                    }
                    t2[bt2 + (size_t)r * m1 + s] = sum;
                    s = s + 1;
                }
                r = r + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void transform_eri_q3(
    int n,
    const double *C,
    int nmo,
    const double *t2,
    double *t3
)
{
    size_t m1;
    size_t m2;
    int i;

    m1 = (size_t)nmo;
    m2 = m1 * m1;
    i = 0;
    while (i < n) {
        int q;
        q = 0;
        while (q < nmo) {
            int r;
            r = 0;
            while (r < nmo) {
                int s;
                s = 0;
                while (s < nmo) {
                    size_t rs;
                    double sum;
                    int j;
                    rs = (size_t)r * m1 + s;
                    sum = 0.0;
                    j = 0;
                    while (j < n) {
                        sum = sum
                            + t2[((size_t)i * n + j) * m2 + rs]
                            * C[j * n + q];
                        j = j + 1;
                    }
                    t3[((size_t)i * m1 + q) * m2 + rs] = sum;
                    s = s + 1;
                }
                r = r + 1;
            }
            q = q + 1;
        }
        i = i + 1;
    }
}

static void transform_eri_q4(
    int n,
    const double *C,
    int nmo,
    const double *t3,
    double *eri_mo
)
{
    size_t m1;
    size_t m2;
    size_t m3;
    int p;

    m1 = (size_t)nmo;
    m2 = m1 * m1;
    m3 = m2 * m1;
    p = 0;
    while (p < nmo) {
        int q;
        q = 0;
        while (q < nmo) {
            int r;
            r = 0;
            while (r < nmo) {
                int s;
                s = 0;
                while (s < nmo) {
                    size_t qrs;
                    double sum;
                    int i;
                    qrs = ((size_t)q * m1 + r) * m1 + s;
                    sum = 0.0;
                    i = 0;
                    while (i < n) {
                        sum = sum
                            + t3[(size_t)i * m3 + qrs]
                            * C[i * n + p];
                        i = i + 1;
                    }
                    eri_mo[((size_t)p * m1 + q) * m2
                           + (size_t)r * m1 + s] = sum;
                    s = s + 1;
                }
                r = r + 1;
            }
            q = q + 1;
        }
        p = p + 1;
    }
}

static void transform_eri_full(
    const MolSystem *M,
    const double *C,
    int nmo,
    double *eri_mo
)
{
    int n;
    size_t n2;
    size_t m1;
    size_t m2;
    size_t m3;
    double *t1;
    double *t2;
    double *t3;

    n = M->nbf;
    n2 = (size_t)n * (size_t)n;
    m1 = (size_t)nmo;
    m2 = m1 * m1;
    m3 = m2 * m1;
    t1 = (double *)calloc((size_t)n * n2 * m1, sizeof(double));
    t2 = (double *)calloc(n2 * m2, sizeof(double));
    t3 = (double *)calloc((size_t)n * m3, sizeof(double));
    transform_eri_q1(M, C, nmo, t1);
    transform_eri_q2(n, C, nmo, t1, t2);
    free(t1);
    transform_eri_q3(n, C, nmo, t2, t3);
    free(t2);
    transform_eri_q4(n, C, nmo, t3, eri_mo);
    free(t3);
}

static size_t emo_idx(int nmo, int p, int q, int r, int s)
{
    size_t m1;
    size_t m2;

    m1 = (size_t)nmo;
    m2 = m1 * m1;
    return ((size_t)p * m1 + q) * m2 + (size_t)r * m1 + s;
}

static double pair_elem_value(
    int ncore,
    int nact,
    int nmo,
    const double *heff,
    const double *eri_mo,
    int a,
    int b,
    int c0,
    int d0
)
{
    double nI;
    double nJ;
    double h1;
    double h2;
    int A;
    int B;
    int C0;
    int D0;

    A = ncore + a;
    B = ncore + b;
    C0 = ncore + c0;
    D0 = ncore + d0;
    if (a == b) {
        nI = 0.5;
    } else {
        nI = 1.0 / sqrt(2.0);
    }
    if (c0 == d0) {
        nJ = 0.5;
    } else {
        nJ = 1.0 / sqrt(2.0);
    }
    h1 = 0.0;
    if (b == d0) {
        h1 = h1 + heff[a * nact + c0];
    }
    if (b == c0) {
        h1 = h1 + heff[a * nact + d0];
    }
    if (a == d0) {
        h1 = h1 + heff[b * nact + c0];
    }
    if (a == c0) {
        h1 = h1 + heff[b * nact + d0];
    }
    h1 = 2.0 * h1;
    h2 = 2.0 * (
        eri_mo[emo_idx(nmo, A, C0, B, D0)]
        + eri_mo[emo_idx(nmo, A, D0, B, C0)]
    );
    return nI * nJ * (h1 + h2);
}

static double eval_mo_dipole_trace(
    int n,
    int nmo,
    const double *D_mo,
    const double *C_rhf,
    const double *Z_ao
)
{
    double elec_z;
    int p;

    elec_z = 0.0;
    p = 0;
    while (p < nmo) {
        int q;
        q = 0;
        while (q < nmo) {
            double dpq;
            dpq = D_mo[p * nmo + q];
            if (fabs(dpq) >= 1.0e-14) {
                double zpq;
                int mu;
                zpq = 0.0;
                mu = 0;
                while (mu < n) {
                    int nu;
                    nu = 0;
                    while (nu < n) {
                        zpq = zpq + C_rhf[mu * n + p]
                            * Z_ao[mu * n + nu]
                            * C_rhf[nu * n + q];
                        nu = nu + 1;
                    }
                    mu = mu + 1;
                }
                elec_z = elec_z + dpq * zpq;
            }
            q = q + 1;
        }
        p = p + 1;
    }
    return elec_z;
}

static double compute_pair_dipole(
    int n,
    int ncore,
    int nact,
    int ncfg,
    const int *pa,
    const int *pb,
    const double *evecs,
    const double *C_rhf,
    const double *Z_ao,
    double zA,
    double ZA,
    double zB,
    double ZB
)
{
    int nmo;
    double *D_mo;
    double *Mmat;
    double elec_z;
    int I;
    int p;

    nmo = ncore + nact;
    D_mo = (double *)calloc(
        (size_t)nmo * (size_t)nmo, sizeof(double)
    );
    Mmat = (double *)calloc(
        (size_t)nact * (size_t)nact, sizeof(double)
    );
    p = 0;
    while (p < ncore) {
        D_mo[p * nmo + p] = 2.0;
        p = p + 1;
    }
    I = 0;
    while (I < ncfg) {
        double v;
        int a;
        int b;
        v = evecs[I * ncfg];
        a = pa[I];
        b = pb[I];
        if (a == b) {
            Mmat[a * nact + a] = v;
        } else {
            Mmat[a * nact + b] = v / sqrt(2.0);
            Mmat[b * nact + a] = v / sqrt(2.0);
        }
        I = I + 1;
    }
    p = 0;
    while (p < nact) {
        int q;
        q = 0;
        while (q < nact) {
            double s;
            int r;
            s = 0.0;
            r = 0;
            while (r < nact) {
                s = s + Mmat[p * nact + r] * Mmat[q * nact + r];
                r = r + 1;
            }
            D_mo[(ncore + p) * nmo + (ncore + q)] = 2.0 * s;
            q = q + 1;
        }
        p = p + 1;
    }
    elec_z = eval_mo_dipole_trace(n, nmo, D_mo, C_rhf, Z_ao);
    free(Mmat);
    free(D_mo);
    return (ZA * zA + ZB * zB - elec_z) * AU_TO_DEBYE;
}

static double build_core_and_heff(
    int ncore,
    int nact,
    int nmo,
    double E_nuc,
    const double *h_mo,
    const double *eri_mo,
    double *heff
)
{
    double E_core;
    int c;
    int p;

    E_core = E_nuc;
    c = 0;
    while (c < ncore) {
        int c2;
        E_core = E_core + 2.0 * h_mo[c * nmo + c];
        c2 = 0;
        while (c2 < ncore) {
            E_core = E_core
                + 2.0 * eri_mo[emo_idx(nmo, c, c, c2, c2)]
                - eri_mo[emo_idx(nmo, c, c2, c2, c)];
            c2 = c2 + 1;
        }
        c = c + 1;
    }
    p = 0;
    while (p < nact) {
        int q;
        q = 0;
        while (q < nact) {
            double v;
            v = h_mo[(ncore + p) * nmo + (ncore + q)];
            c = 0;
            while (c < ncore) {
                v = v
                    + 2.0 * eri_mo[emo_idx(nmo, ncore + p,
                                           ncore + q, c, c)]
                    - eri_mo[emo_idx(nmo, ncore + p, c,
                                     c, ncore + q)];
                c = c + 1;
            }
            heff[p * nact + q] = v;
            q = q + 1;
        }
        p = p + 1;
    }
    return E_core;
}

static double solve_iris_coupled_pair(
    const MolSystem *M,
    const double *C_rhf,
    int ncore,
    int nact,
    double E_nuc,
    const double *Z_ao,
    double zA,
    double ZA,
    double zB,
    double ZB,
    double *dipole_z_out
)
{
    int n;
    int nmo;
    int ncfg;
    double *h_mo;
    double *eri_mo;
    double *heff;
    int *pa;
    int *pb;
    double *Hmat;
    double *evals;
    double *evecs;
    double E_core;
    double E_tot;
    int p;
    int idx;
    int I;

    n = M->nbf;
    nmo = ncore + nact;
    h_mo = (double *)calloc(
        (size_t)nmo * (size_t)nmo, sizeof(double)
    );
    eri_mo = (double *)calloc(
        (size_t)nmo * (size_t)nmo * (size_t)nmo * (size_t)nmo,
        sizeof(double)
    );
    transform_h_mo(M, C_rhf, nmo, h_mo);
    transform_eri_full(M, C_rhf, nmo, eri_mo);
    heff = (double *)calloc(
        (size_t)nact * (size_t)nact, sizeof(double)
    );
    E_core = build_core_and_heff(
        ncore, nact, nmo, E_nuc, h_mo, eri_mo, heff
    );
    ncfg = nact * (nact + 1) / 2;
    pa = (int *)malloc((size_t)ncfg * sizeof(int));
    pb = (int *)malloc((size_t)ncfg * sizeof(int));
    idx = 0;
    p = 0;
    while (p < nact) {
        int q;
        q = p;
        while (q < nact) {
            pa[idx] = p;
            pb[idx] = q;
            idx = idx + 1;
            q = q + 1;
        }
        p = p + 1;
    }
    Hmat = (double *)calloc(
        (size_t)ncfg * (size_t)ncfg, sizeof(double)
    );
    I = 0;
    while (I < ncfg) {
        int J;
        J = I;
        while (J < ncfg) {
            double val;
            val = pair_elem_value(
                ncore, nact, nmo, heff, eri_mo,
                pa[I], pb[I], pa[J], pb[J]
            );
            Hmat[I * ncfg + J] = val;
            Hmat[J * ncfg + I] = val;
            J = J + 1;
        }
        I = I + 1;
    }
    evals = (double *)malloc((size_t)ncfg * sizeof(double));
    evecs = (double *)malloc(
        (size_t)ncfg * (size_t)ncfg * sizeof(double)
    );
    jacobi_eigen(ncfg, Hmat, evals, evecs);
    E_tot = E_core + evals[0];
    if (dipole_z_out != NULL && Z_ao != NULL) {
        *dipole_z_out = compute_pair_dipole(
            n, ncore, nact, ncfg, pa, pb, evecs, C_rhf,
            Z_ao, zA, ZA, zB, ZB
        );
    }
    free(h_mo);
    free(eri_mo);
    free(heff);
    free(pa);
    free(pb);
    free(Hmat);
    free(evals);
    free(evecs);
    return E_tot;
}

static double mo_eri_4(
    const MolSystem *M,
    const double *C,
    int p,
    int q,
    int r,
    int s
)
{
    int n;
    size_t n2;
    double sum;
    int i;

    n = M->nbf;
    n2 = (size_t)n * (size_t)n;
    sum = 0.0;
    i = 0;
    while (i < n) {
        int j;
        double ci;
        ci = C[i * n + p];
        if (fabs(ci) >= 1.0e-12) {
            j = 0;
            while (j < n) {
                double cj;
                cj = C[j * n + q];
                if (fabs(cj) >= 1.0e-12) {
                    int k;
                    k = 0;
                    while (k < n) {
                        double ck;
                        ck = C[k * n + r];
                        if (fabs(ck) >= 1.0e-12) {
                            int l;
                            size_t base;
                            base = ((size_t)i * n + j) * n2
                                + (size_t)k * n;
                            l = 0;
                            while (l < n) {
                                sum = sum + ci * cj * ck
                                    * C[l * n + s]
                                    * M->eri[base + l];
                                l = l + 1;
                            }
                        }
                        k = k + 1;
                    }
                }
                j = j + 1;
            }
        }
        i = i + 1;
    }
    return sum;
}

static void build_rpa_op_ia(
    int n,
    const double *C,
    int virt_start,
    int nv,
    const double *Op_ao,
    double *op_ia
)
{
    int a;

    a = 0;
    while (a < nv) {
        int ia;
        double d;
        int i;
        ia = virt_start + a;
        d = 0.0;
        i = 0;
        while (i < n) {
            int j;
            j = 0;
            while (j < n) {
                d = d + C[i * n + 0] * Op_ao[i * n + j]
                    * C[j * n + ia];
                j = j + 1;
            }
            i = i + 1;
        }
        op_ia[a] = d;
        a = a + 1;
    }
}

static void build_rpa_ab_mats(
    const MolSystem *M,
    const double *C,
    const double *w,
    int n_occ,
    int virt_start,
    int nv,
    double *ApB,
    double *AmB
)
{
    int a;

    a = 0;
    while (a < nv) {
        int b;
        int ia;
        ia = virt_start + a;
        b = 0;
        while (b < nv) {
            int ib;
            double vA;
            double vB;
            ib = virt_start + b;
            vA = 0.0;
            if (a == b) {
                vA = w[ia] - w[0];
            }
            vB = 0.0;
            if (n_occ > 0) {
                double ia_jb;
                double ij_ab;
                double ib_ja;
                ia_jb = mo_eri_4(M, C, 0, ia, 0, ib);
                ij_ab = mo_eri_4(M, C, 0, 0, ia, ib);
                ib_ja = mo_eri_4(M, C, 0, ib, 0, ia);
                vA = vA + 2.0 * ia_jb - ij_ab;
                vB = 2.0 * ia_jb - ib_ja;
            }
            ApB[a * nv + b] = vA + vB;
            AmB[a * nv + b] = vA - vB;
            b = b + 1;
        }
        a = a + 1;
    }
}

static void build_sym_sqrt(
    int nv,
    const double *ev,
    const double *U,
    double *sq
)
{
    int a;

    a = 0;
    while (a < nv) {
        int b;
        b = 0;
        while (b < nv) {
            double s;
            int k;
            s = 0.0;
            k = 0;
            while (k < nv) {
                double ek;
                ek = ev[k];
                if (ek < 1.0e-12) {
                    ek = 1.0e-12;
                }
                s = s + U[a * nv + k] * sqrt(ek) * U[b * nv + k];
                k = k + 1;
            }
            sq[a * nv + b] = s;
            b = b + 1;
        }
        a = a + 1;
    }
}

static void compute_rpa_channel(
    const MolSystem *M,
    const double *C,
    const double *w,
    int n_occ,
    int virt_start,
    int virt_end,
    const double *Op_ao,
    int *n_modes_out,
    double *wm_out,
    double *fm_out,
    double *alpha0_out
)
{
    int nv;
    double ApB[MAX_BF * MAX_BF];
    double AmB[MAX_BF * MAX_BF];
    double op_ia[MAX_BF];
    double ev_m[MAX_BF];
    double U_m[MAX_BF * MAX_BF];
    double sq[MAX_BF * MAX_BF];
    double T1[MAX_BF * MAX_BF];
    double Smat[MAX_BF * MAX_BF];
    double om2[MAX_BF];
    double Z[MAX_BF * MAX_BF];
    double alpha0;
    int a;

    nv = virt_end - virt_start;
    memset(ApB, 0, sizeof(ApB));
    memset(AmB, 0, sizeof(AmB));
    memset(sq, 0, sizeof(sq));
    build_rpa_op_ia(M->nbf, C, virt_start, nv, Op_ao, op_ia);
    build_rpa_ab_mats(M, C, w, n_occ, virt_start, nv, ApB, AmB);
    jacobi_eigen(nv, AmB, ev_m, U_m);
    build_sym_sqrt(nv, ev_m, U_m, sq);
    matmul_nn(nv, sq, ApB, T1);
    matmul_nn(nv, T1, sq, Smat);
    jacobi_eigen(nv, Smat, om2, Z);
    *n_modes_out = nv;
    alpha0 = 0.0;
    a = 0;
    while (a < nv) {
        double om;
        double td;
        double fm;
        int b;
        if (om2[a] > 1.0e-12) {
            om = sqrt(om2[a]);
        } else {
            om = 1.0e-6;
        }
        td = 0.0;
        b = 0;
        while (b < nv) {
            double u;
            int k;
            u = 0.0;
            k = 0;
            while (k < nv) {
                u = u + sq[b * nv + k] * Z[k * nv + a];
                k = k + 1;
            }
            td = td + op_ia[b] * u;
            b = b + 1;
        }
        if (n_occ > 0) {
            fm = 4.0 * td * td;
        } else {
            fm = 2.0 * td * td;
        }
        wm_out[a] = om;
        fm_out[a] = fm;
        alpha0 = alpha0 + fm / (om * om);
        a = a + 1;
    }
    *alpha0_out = alpha0;
}

static void integrate_casimir_polder(AtomMultipoleResponse *AR)
{
    double xq[48];
    double wq[48];
    int q;

    gauss_legendre(48, xq, wq);
    AR->C6 = 0.0;
    AR->C8 = 0.0;
    AR->C10 = 0.0;
    q = 0;
    while (q < 48) {
        double t;
        double om;
        double dom;
        double a1;
        double a2;
        int m;
        t = 0.5 * (xq[q] + 1.0);
        om = t / (1.0 - t);
        dom = 0.5 / ((1.0 - t) * (1.0 - t));
        a1 = 0.0;
        m = 0;
        while (m < AR->n1) {
            a1 = a1 + AR->f1[m] / (AR->w1[m] * AR->w1[m] + om * om);
            m = m + 1;
        }
        a2 = 0.0;
        m = 0;
        while (m < AR->n2) {
            a2 = a2 + AR->f2[m] / (AR->w2[m] * AR->w2[m] + om * om);
            m = m + 1;
        }
        AR->C6 = AR->C6 + (3.0 / M_PI) * a1 * a1 * wq[q] * dom;
        AR->C8 = AR->C8 + (15.0 / M_PI) * a1 * a2 * wq[q] * dom;
        AR->C10 = AR->C10 + (35.0 / M_PI) * a2 * a2 * wq[q] * dom;
        q = q + 1;
    }
}

static void fill_atom_op(
    int nbf,
    const BasisFunc *bfs,
    int kind,
    double *Op
)
{
    int i;

    i = 0;
    while (i < nbf) {
        int j;
        j = 0;
        while (j < nbf) {
            if (kind == 1) {
                Op[i * nbf + j] = dipole_z_bf(&bfs[i], &bfs[j]);
            } else {
                Op[i * nbf + j] = quad_zz_origin_bf(&bfs[i], &bfs[j]);
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void run_atom_sp_dipole(
    double Z,
    int n_occ,
    const double *ex_s,
    int ns,
    const double *ex_p,
    int np,
    AtomMultipoleResponse *AR
)
{
    BasisFunc bfs[MAX_BF];
    MolSystem M;
    double C[MAX_BF * MAX_BF];
    double w[MAX_BF];
    double Op[MAX_BF * MAX_BF];
    double r2_exp;
    int nbf;
    int i;

    nbf = 0;
    i = 0;
    while (i < ns) {
        bfs[nbf].alpha = ex_s[i];
        bfs[nbf].x = 0.0;
        bfs[nbf].y = 0.0;
        bfs[nbf].z = 0.0;
        bfs[nbf].lx = 0;
        bfs[nbf].ly = 0;
        bfs[nbf].lz = 0;
        bfs[nbf].norm = bf_norm(ex_s[i], 0, 0, 0);
        nbf = nbf + 1;
        i = i + 1;
    }
    i = 0;
    while (i < np) {
        bfs[nbf].alpha = ex_p[i];
        bfs[nbf].x = 0.0;
        bfs[nbf].y = 0.0;
        bfs[nbf].z = 0.0;
        bfs[nbf].lx = 0;
        bfs[nbf].ly = 0;
        bfs[nbf].lz = 1;
        bfs[nbf].norm = bf_norm(ex_p[i], 0, 0, 1);
        nbf = nbf + 1;
        i = i + 1;
    }
    init_system(&M, nbf, bfs, 0.0, Z, 0.0, 0.0);
    if (n_occ > 0) {
        run_rhf(&M, n_occ, 0.0, C, w);
    } else {
        solve_gen_eigen(nbf, M.H, M.S, w, C);
    }
    r2_exp = 0.0;
    i = 0;
    while (i < nbf) {
        int j;
        j = 0;
        while (j < nbf) {
            r2_exp = r2_exp + C[i * nbf + 0] * C[j * nbf + 0]
                * r2_origin_bf(&bfs[i], &bfs[j]);
            j = j + 1;
        }
        i = i + 1;
    }
    AR->sigma = sqrt(r2_exp / 3.0);
    fill_atom_op(nbf, bfs, 1, Op);
    compute_rpa_channel(
        &M, C, w, n_occ, 1, nbf, Op,
        &AR->n1, AR->w1, AR->f1, &AR->alpha1_0
    );
    free_system(&M);
}

static void run_atom_sd_quad(
    double Z,
    int n_occ,
    const double *ex_s,
    int ns,
    const double *ex_d,
    int nd,
    AtomMultipoleResponse *AR
)
{
    BasisFunc bfs[MAX_BF];
    MolSystem M;
    double C[MAX_BF * MAX_BF];
    double w[MAX_BF];
    double Op[MAX_BF * MAX_BF];
    int nbf;
    int i;

    nbf = 0;
    i = 0;
    while (i < ns) {
        bfs[nbf].alpha = ex_s[i];
        bfs[nbf].x = 0.0;
        bfs[nbf].y = 0.0;
        bfs[nbf].z = 0.0;
        bfs[nbf].lx = 0;
        bfs[nbf].ly = 0;
        bfs[nbf].lz = 0;
        bfs[nbf].norm = bf_norm(ex_s[i], 0, 0, 0);
        nbf = nbf + 1;
        i = i + 1;
    }
    i = 0;
    while (i < nd) {
        bfs[nbf].alpha = ex_d[i];
        bfs[nbf].x = 0.0;
        bfs[nbf].y = 0.0;
        bfs[nbf].z = 0.0;
        bfs[nbf].lx = 2;
        bfs[nbf].ly = 0;
        bfs[nbf].lz = 0;
        bfs[nbf].norm = bf_norm(ex_d[i], 2, 0, 0);
        nbf = nbf + 1;
        bfs[nbf].alpha = ex_d[i];
        bfs[nbf].x = 0.0;
        bfs[nbf].y = 0.0;
        bfs[nbf].z = 0.0;
        bfs[nbf].lx = 0;
        bfs[nbf].ly = 2;
        bfs[nbf].lz = 0;
        bfs[nbf].norm = bf_norm(ex_d[i], 0, 2, 0);
        nbf = nbf + 1;
        bfs[nbf].alpha = ex_d[i];
        bfs[nbf].x = 0.0;
        bfs[nbf].y = 0.0;
        bfs[nbf].z = 0.0;
        bfs[nbf].lx = 0;
        bfs[nbf].ly = 0;
        bfs[nbf].lz = 2;
        bfs[nbf].norm = bf_norm(ex_d[i], 0, 0, 2);
        nbf = nbf + 1;
        i = i + 1;
    }
    init_system(&M, nbf, bfs, 0.0, Z, 0.0, 0.0);
    if (n_occ > 0) {
        run_rhf(&M, n_occ, 0.0, C, w);
    } else {
        solve_gen_eigen(nbf, M.H, M.S, w, C);
    }
    fill_atom_op(nbf, bfs, 2, Op);
    compute_rpa_channel(
        &M, C, w, n_occ, 1, nbf, Op,
        &AR->n2, AR->w2, AR->f2, &AR->alpha2_0
    );
    free_system(&M);
}

static void compute_atom_multipole(
    double Z,
    int n_occ,
    const double *ex_s,
    int ns,
    const double *ex_p,
    int np,
    const double *ex_d,
    int nd,
    AtomMultipoleResponse *AR
)
{
    run_atom_sp_dipole(Z, n_occ, ex_s, ns, ex_p, np, AR);
    run_atom_sd_quad(Z, n_occ, ex_s, ns, ex_d, nd, AR);
    integrate_casimir_polder(AR);
}

static double sheath_damp(int order, double x)
{
    double s;
    double term;
    int k;

    s = 1.0;
    term = 1.0;
    k = 1;
    while (k <= order) {
        term = term * x / (double)k;
        s = s + term;
        k = k + 1;
    }
    return 1.0 - exp(-x) * s;
}

static double eval_maxwell_multipole_disp(
    const AtomMultipoleResponse *AR,
    double R
)
{
    double a;
    double u;
    double e;
    double er;
    double g1;
    double g2;
    double T_xx;
    double T_zz;
    double xq[48];
    double wq[48];
    double E_dip;
    double x;
    double E_higher;
    int q;

    a = 1.0 / (2.0 * AR->sigma);
    u = a * R;
    e = exp(-u * u);
    er = erf(u);
    g1 = er - (2.0 / sqrt(M_PI)) * u * e;
    g2 = er - (2.0 / sqrt(M_PI)) * u * (1.0 + u * u) * e;
    T_xx = -g1 / (R * R * R);
    T_zz = 2.0 * g2 / (R * R * R);
    gauss_legendre(48, xq, wq);
    E_dip = 0.0;
    q = 0;
    while (q < 48) {
        double t;
        double om;
        double dom;
        double a1;
        double xz;
        double xx;
        int m;
        t = 0.5 * (xq[q] + 1.0);
        om = t / (1.0 - t);
        dom = 0.5 / ((1.0 - t) * (1.0 - t));
        a1 = 0.0;
        m = 0;
        while (m < AR->n1) {
            a1 = a1 + AR->f1[m] / (AR->w1[m] * AR->w1[m] + om * om);
            m = m + 1;
        }
        xz = a1 * a1 * T_zz * T_zz;
        xx = a1 * a1 * T_xx * T_xx;
        if (xz > 0.999) {
            xz = 0.999;
        }
        if (xx > 0.999) {
            xx = 0.999;
        }
        E_dip = E_dip + (1.0 / (2.0 * M_PI))
            * (log(1.0 - xz) + 2.0 * log(1.0 - xx)) * wq[q] * dom;
        q = q + 1;
    }
    x = (sqrt(2.0) / AR->sigma) * R;
    E_higher = -sheath_damp(8, x) * AR->C8 / pow(R, 8.0)
        - sheath_damp(10, x) * AR->C10 / pow(R, 10.0);
    return E_dip + E_higher;
}

static void push_bf(
    BasisFunc *bfs,
    int *nbf,
    double alpha,
    double zc,
    int lx,
    int ly,
    int lz
)
{
    int k;

    k = *nbf;
    bfs[k].alpha = alpha;
    bfs[k].x = 0.0;
    bfs[k].y = 0.0;
    bfs[k].z = zc;
    bfs[k].lx = lx;
    bfs[k].ly = ly;
    bfs[k].lz = lz;
    bfs[k].norm = bf_norm(alpha, lx, ly, lz);
    *nbf = k + 1;
}

static void run_bench_h2plus(void)
{
    double h_s[6] = {
        33.865, 5.09479, 1.15879, 0.32584, 0.10274, 0.036
    };
    double h_p[2] = {1.20, 0.32};
    double Rs[7] = {1.5, 2.0, 2.5, 3.5, 5.0, 7.0, 10.0};
    double ref[7] = {
        -0.5823, -0.6026, -0.5938, -0.5597, -0.5244, -0.5065, -0.5006
    };
    int ir;

    printf("=== TEST 1: H2+ DISSOCIATION (SELF-INTERACTION) ===\n");
    printf(
        "%6s %10s %10s %10s %11s %11s\n",
        "R(a0)", "Exact(Ha)", "KS-LDA", "Iris",
        "LDA(kcal)", "Iris(kcal)"
    );
    ir = 0;
    while (ir < 7) {
        BasisFunc bfs[MAX_BF];
        MolSystem M;
        double w[MAX_BF];
        double C[MAX_BF * MAX_BF];
        double R;
        double E_iris;
        double E_lda;
        int nbf;
        int a;
        R = Rs[ir];
        nbf = 0;
        a = 0;
        while (a < 2) {
            double zc;
            int i;
            if (a == 0) {
                zc = -0.5 * R;
            } else {
                zc = 0.5 * R;
            }
            i = 0;
            while (i < 6) {
                push_bf(bfs, &nbf, h_s[i], zc, 0, 0, 0);
                i = i + 1;
            }
            i = 0;
            while (i < 2) {
                push_bf(bfs, &nbf, h_p[i], zc, 0, 0, 1);
                i = i + 1;
            }
            a = a + 1;
        }
        init_system(&M, nbf, bfs, -0.5 * R, 1.0, 0.5 * R, 1.0);
        solve_gen_eigen(nbf, M.H, M.S, w, C);
        E_iris = w[0] + 1.0 / R;
        E_lda = run_ks_lda(&M, 1.0, R, 1.0 / R);
        printf(
            "%6.2f %10.5f %10.5f %10.5f %+11.2f %+11.2f\n",
            R, ref[ir], E_lda, E_iris,
            (E_lda - ref[ir]) * HA_TO_KCAL,
            (E_iris - ref[ir]) * HA_TO_KCAL
        );
        free_system(&M);
        ir = ir + 1;
    }
}

static void run_bench_h2(void)
{
    double h_s[5] = {33.865, 5.09479, 1.15879, 0.32584, 0.10274};
    double h_p[2] = {1.20, 0.30};
    double Rs[7] = {1.0, 1.4, 2.0, 3.0, 4.5, 6.0, 10.0};
    double ref[7] = {
        -1.1245, -1.1745, -1.1381, -1.0573, -1.0079, -1.0008, -1.0000
    };
    int ir;

    printf("\n=== TEST 2: H2 DISSOCIATION (COVALENT PAIR) ===\n");
    printf(
        "%6s %10s %10s %10s %10s %10s %10s\n",
        "R(a0)", "Exact", "RKS-LDA", "RHF", "Iris",
        "LDA_err", "Iris_err"
    );
    ir = 0;
    while (ir < 7) {
        BasisFunc bfs[MAX_BF];
        MolSystem M;
        double C_rhf[MAX_BF * MAX_BF];
        double w_rhf[MAX_BF];
        double R;
        double E_rhf;
        double E_lda;
        double E_iris;
        int nbf;
        int a;
        R = Rs[ir];
        nbf = 0;
        a = 0;
        while (a < 2) {
            double zc;
            int i;
            if (a == 0) {
                zc = -0.5 * R;
            } else {
                zc = 0.5 * R;
            }
            i = 0;
            while (i < 5) {
                push_bf(bfs, &nbf, h_s[i], zc, 0, 0, 0);
                i = i + 1;
            }
            i = 0;
            while (i < 2) {
                push_bf(bfs, &nbf, h_p[i], zc, 1, 0, 0);
                push_bf(bfs, &nbf, h_p[i], zc, 0, 1, 0);
                push_bf(bfs, &nbf, h_p[i], zc, 0, 0, 1);
                i = i + 1;
            }
            a = a + 1;
        }
        init_system(&M, nbf, bfs, -0.5 * R, 1.0, 0.5 * R, 1.0);
        E_rhf = run_rhf(&M, 1, 1.0 / R, C_rhf, w_rhf);
        E_lda = run_ks_lda(&M, 2.0, R, 1.0 / R);
        E_iris = solve_iris_coupled_pair(
            &M, C_rhf, 0, nbf, 1.0 / R,
            NULL, -0.5 * R, 1.0, 0.5 * R, 1.0, NULL
        );
        printf(
            "%6.2f %10.5f %10.5f %10.5f %10.5f %+10.2f %+10.2f\n",
            R, ref[ir], E_lda, E_rhf, E_iris,
            (E_lda - ref[ir]) * HA_TO_KCAL,
            (E_iris - ref[ir]) * HA_TO_KCAL
        );
        free_system(&M);
        ir = ir + 1;
    }
}

static void run_bench_he2(const AtomMultipoleResponse *AR_He)
{
    double he_s[7] = {120.0, 26.0, 6.5, 1.85, 0.58, 0.20, 0.075};
    double he_p[2] = {0.95, 0.28};
    double Rs[8] = {4.5, 5.0, 5.3, 5.6, 6.0, 6.5, 7.5, 9.0};
    double ref_K[8] = {
        68.0, 4.4, -7.8, -10.95, -9.8, -6.7, -2.9, -0.9
    };
    double E_he_rhf_atom;
    double E_he_lda_atom;
    int ir;

    {
        BasisFunc bfs[MAX_BF];
        MolSystem M;
        int nbf;
        int i;
        nbf = 0;
        i = 0;
        while (i < 7) {
            push_bf(bfs, &nbf, he_s[i], 0.0, 0, 0, 0);
            i = i + 1;
        }
        init_system(&M, nbf, bfs, 0.0, 2.0, 0.0, 0.0);
        E_he_rhf_atom = run_rhf(&M, 1, 0.0, NULL, NULL);
        E_he_lda_atom = run_ks_lda(&M, 2.0, 0.0, 0.0);
        free_system(&M);
    }
    printf("\n=== TEST 3: He2 VAN DER WAALS CURVE (KELVIN) ===\n");
    printf(
        "%6s %9s %9s %9s %9s %10s\n",
        "R(a0)", "Exact(K)", "LDA(K)", "RHF(K)",
        "Disp(K)", "Iris(K)"
    );
    ir = 0;
    while (ir < 8) {
        BasisFunc bfs[MAX_BF];
        MolSystem M;
        double R;
        double E_rhf;
        double E_lda;
        double dE_rhf;
        double dE_lda;
        double E_disp;
        double dE_iris;
        int nbf;
        int a;
        R = Rs[ir];
        nbf = 0;
        a = 0;
        while (a < 2) {
            double zc;
            int i;
            if (a == 0) {
                zc = -0.5 * R;
            } else {
                zc = 0.5 * R;
            }
            i = 0;
            while (i < 7) {
                push_bf(bfs, &nbf, he_s[i], zc, 0, 0, 0);
                i = i + 1;
            }
            i = 0;
            while (i < 2) {
                push_bf(bfs, &nbf, he_p[i], zc, 0, 0, 1);
                i = i + 1;
            }
            a = a + 1;
        }
        init_system(&M, nbf, bfs, -0.5 * R, 2.0, 0.5 * R, 2.0);
        E_rhf = run_rhf(&M, 2, 4.0 / R, NULL, NULL);
        E_lda = run_ks_lda(&M, 4.0, R, 4.0 / R);
        dE_rhf = (E_rhf - 2.0 * E_he_rhf_atom) * HA_TO_KELVIN;
        dE_lda = (E_lda - 2.0 * E_he_lda_atom) * HA_TO_KELVIN;
        E_disp = eval_maxwell_multipole_disp(AR_He, R) * HA_TO_KELVIN;
        dE_iris = dE_rhf + E_disp;
        printf(
            "%6.2f %+9.2f %+9.2f %+9.2f %+9.2f %+10.2f\n",
            R, ref_K[ir], dE_lda, dE_rhf, E_disp, dE_iris
        );
        free_system(&M);
        ir = ir + 1;
    }
}

static double isolated_li_plus_h(
    const double *li_s,
    int nli,
    const double *h_s,
    int nh
)
{
    BasisFunc bfs[MAX_BF];
    MolSystem M;
    double C_li[MAX_BF * MAX_BF];
    double w_li[MAX_BF];
    double F_v[MAX_BF * MAX_BF];
    double wv[MAX_BF];
    double Cv[MAX_BF * MAX_BF];
    double E_core_li;
    double E_li;
    double E_h;
    size_t n2;
    int nbf;
    int i;

    nbf = 0;
    i = 0;
    while (i < nli) {
        push_bf(bfs, &nbf, li_s[i], 0.0, 0, 0, 0);
        i = i + 1;
    }
    init_system(&M, nbf, bfs, 0.0, 3.0, 0.0, 0.0);
    E_core_li = run_rhf(&M, 1, 0.0, C_li, w_li);
    n2 = (size_t)nbf * (size_t)nbf;
    i = 0;
    while (i < nbf) {
        int j;
        j = 0;
        while (j < nbf) {
            double v;
            int k;
            v = M.H[i * nbf + j];
            k = 0;
            while (k < nbf) {
                int l;
                l = 0;
                while (l < nbf) {
                    double Pkl;
                    size_t iJ;
                    size_t iK;
                    Pkl = 2.0 * C_li[k * nbf + 0] * C_li[l * nbf + 0];
                    iJ = ((size_t)i * nbf + j) * n2
                        + (size_t)k * nbf + l;
                    iK = ((size_t)i * nbf + l) * n2
                        + (size_t)k * nbf + j;
                    v = v + Pkl * (M.eri[iJ] - 0.5 * M.eri[iK]);
                    l = l + 1;
                }
                k = k + 1;
            }
            F_v[i * nbf + j] = v;
            j = j + 1;
        }
        i = i + 1;
    }
    solve_gen_eigen(nbf, F_v, M.S, wv, Cv);
    E_li = E_core_li + wv[1];
    free_system(&M);
    nbf = 0;
    i = 0;
    while (i < nh) {
        push_bf(bfs, &nbf, h_s[i], 0.0, 0, 0, 0);
        i = i + 1;
    }
    init_system(&M, nbf, bfs, 0.0, 1.0, 0.0, 0.0);
    solve_gen_eigen(nbf, M.H, M.S, wv, Cv);
    E_h = wv[0];
    free_system(&M);
    return E_li + E_h;
}

static double rhf_dipole_z(
    int nbf,
    int n_occ,
    const double *C_rhf,
    const double *Z_ao,
    double zA,
    double ZA,
    double zB,
    double ZB
)
{
    double elec_z;
    int occ;

    elec_z = 0.0;
    occ = 0;
    while (occ < n_occ) {
        int i;
        i = 0;
        while (i < nbf) {
            int j;
            j = 0;
            while (j < nbf) {
                elec_z = elec_z + 2.0 * C_rhf[i * nbf + occ]
                    * C_rhf[j * nbf + occ] * Z_ao[i * nbf + j];
                j = j + 1;
            }
            i = i + 1;
        }
        occ = occ + 1;
    }
    return (ZA * zA + ZB * zB - elec_z) * AU_TO_DEBYE;
}

static void run_bench_lih(void)
{
    double li_s[7] = {
        921.3, 138.7, 31.94, 9.353, 3.158, 0.630, 0.072
    };
    double li_p[2] = {0.35, 0.08};
    double h_s[5] = {33.865, 5.09479, 1.15879, 0.32584, 0.10274};
    double h_p[1] = {0.75};
    double Rs[8] = {2.2, 2.6, 3.015, 3.6, 4.5, 6.0, 9.0, 12.0};
    double E_lda[8];
    double E_rhf[8];
    double E_iris[8];
    double mu_rhf[8];
    double mu_iris[8];
    double E_sep;
    int ir;

    E_sep = isolated_li_plus_h(li_s, 7, h_s, 5);
    ir = 0;
    while (ir < 8) {
        BasisFunc bfs[MAX_BF];
        MolSystem M;
        double Z_ao[MAX_BF * MAX_BF];
        double C_rhf[MAX_BF * MAX_BF];
        double w_rhf[MAX_BF];
        double R;
        double zLi;
        double zH;
        int nbf;
        int i;
        R = Rs[ir];
        zLi = -0.5 * R;
        zH = 0.5 * R;
        nbf = 0;
        i = 0;
        while (i < 7) {
            push_bf(bfs, &nbf, li_s[i], zLi, 0, 0, 0);
            i = i + 1;
        }
        i = 0;
        while (i < 2) {
            push_bf(bfs, &nbf, li_p[i], zLi, 1, 0, 0);
            push_bf(bfs, &nbf, li_p[i], zLi, 0, 1, 0);
            push_bf(bfs, &nbf, li_p[i], zLi, 0, 0, 1);
            i = i + 1;
        }
        i = 0;
        while (i < 5) {
            push_bf(bfs, &nbf, h_s[i], zH, 0, 0, 0);
            i = i + 1;
        }
        push_bf(bfs, &nbf, h_p[0], zH, 1, 0, 0);
        push_bf(bfs, &nbf, h_p[0], zH, 0, 1, 0);
        push_bf(bfs, &nbf, h_p[0], zH, 0, 0, 1);
        init_system(&M, nbf, bfs, zLi, 3.0, zH, 1.0);
        i = 0;
        while (i < nbf) {
            int j;
            j = 0;
            while (j < nbf) {
                Z_ao[i * nbf + j] = dipole_z_bf(&bfs[i], &bfs[j]);
                j = j + 1;
            }
            i = i + 1;
        }
        E_rhf[ir] = run_rhf(&M, 2, 3.0 / R, C_rhf, w_rhf);
        mu_rhf[ir] = rhf_dipole_z(
            nbf, 2, C_rhf, Z_ao, zLi, 3.0, zH, 1.0
        );
        E_lda[ir] = run_ks_lda(&M, 4.0, R, 3.0 / R);
        E_iris[ir] = solve_iris_coupled_pair(
            &M, C_rhf, 1, nbf - 1, 3.0 / R, Z_ao,
            zLi, 3.0, zH, 1.0, &mu_iris[ir]
        );
        free_system(&M);
        ir = ir + 1;
    }
    printf("\n=== TEST 4: LiH POLAR DISSOCIATION & DIPOLE ===\n");
    printf("Exact: De = -58.0 kcal/mol at R = 3.015 a0, mu = 5.88 D\n");
    printf(
        "%6s %9s %9s %9s %9s %9s\n",
        "R(a0)", "dE_LDA", "dE_RHF", "dE_Iris",
        "mu_RHF", "mu_Iris"
    );
    ir = 0;
    while (ir < 8) {
        printf(
            "%6.3f %+9.2f %+9.2f %+9.2f %+9.2f %+9.2f\n",
            Rs[ir],
            (E_lda[ir] - E_lda[7]) * HA_TO_KCAL,
            (E_rhf[ir] - E_rhf[7]) * HA_TO_KCAL,
            (E_iris[ir] - E_sep) * HA_TO_KCAL,
            mu_rhf[ir],
            mu_iris[ir]
        );
        ir = ir + 1;
    }
}

int main(void)
{
    double he_s[7] = {120.0, 26.0, 6.5, 1.85, 0.58, 0.20, 0.075};
    double he_p[4] = {3.2, 0.95, 0.28, 0.08};
    double he_d[3] = {2.2, 0.65, 0.18};
    AtomMultipoleResponse AR_He;

    compute_atom_multipole(
        2.0, 1, he_s, 7, he_p, 4, he_d, 3, &AR_He
    );
    printf(
        "He RPA response: alpha1=%.4f (exact 1.383), "
        "C6=%.4f (exact 1.461), C8=%.2f (exact 14.11), "
        "sigma=%.4f a0\n\n",
        AR_He.alpha1_0, AR_He.C6, AR_He.C8, AR_He.sigma
    );
    run_bench_h2plus();
    run_bench_h2();
    run_bench_he2(&AR_He);
    run_bench_lih();
    return 0;
}
