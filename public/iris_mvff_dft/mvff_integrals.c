#include "mvff_types.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    double pa[3];
    double pb[3];
    double pc[3];
    double inv2g;
    double fm[9];
} NucCtx;

typedef struct {
    double pa[3];
    double pb[3];
    double qc[3];
    double qd[3];
    double wp[3];
    double wq[3];
    double inv2p;
    double inv2q;
    double inv2pq;
    double rp;
    double rq;
    double fm[11];
} EriCtx;

static double dfact(int n) {
    double r;
    r = 1.0;
    while (n > 1) {
        r = r * (double)n;
        n = n - 2;
    }
    return r;
}

static double prim_norm(double a, int lx, int ly, int lz) {
    int ltot;
    double num;
    double den;
    ltot = lx + ly + lz;
    num = pow(2.0 * a / MVFF_PI, 0.75) * pow(4.0 * a, 0.5 * ltot);
    den = sqrt(dfact(2 * lx - 1) * dfact(2 * ly - 1)
               * dfact(2 * lz - 1));
    return num / den;
}

static double boys_series_et(int m, double t_val, double et) {
    double term;
    double sum;
    int k;
    term = 1.0 / (2.0 * m + 1.0);
    sum = term;
    k = 1;
    while (k < 80) {
        term = term * (2.0 * t_val) / (2.0 * m + 2.0 * k + 1.0);
        sum = sum + term;
        if (term < 1e-16 * sum) {
            k = 80;
        }
        k = k + 1;
    }
    return et * sum;
}

static void boys_table(int m_max, double t_val, double *out) {
    int m;
    if (t_val < 1e-10) {
        m = 0;
        while (m <= m_max) {
            out[m] = 1.0 / (2.0 * m + 1.0);
            m = m + 1;
        }
    } else if (t_val > 35.0) {
        out[0] = 0.5 * sqrt(MVFF_PI / t_val);
        m = 1;
        while (m <= m_max) {
            out[m] = out[m - 1] * ((double)m - 0.5) / t_val;
            m = m + 1;
        }
    } else if (t_val < 18.0) {
        double et;
        et = exp(-t_val);
        out[m_max] = boys_series_et(m_max, t_val, et);
        m = m_max;
        while (m > 0) {
            out[m - 1] = (2.0 * t_val * out[m] + et)
                         / (2.0 * (double)m - 1.0);
            m = m - 1;
        }
    } else {
        double et;
        et = exp(-t_val);
        out[0] = 0.5 * sqrt(MVFF_PI / t_val) * erf(sqrt(t_val));
        m = 1;
        while (m <= m_max) {
            out[m] = ((2.0 * (double)m - 1.0) * out[m - 1] - et)
                     / (2.0 * t_val);
            m = m + 1;
        }
    }
}

void mvff_boys_table(int m_max, double t_val, double *out) {
    boys_table(m_max, t_val, out);
}

static double ov1d(int l1, int l2, double pa, double pb, double g) {
    double mat[6][6];
    double inv2g;
    int i;
    int j;
    double t1;
    double t2;
    memset(mat, 0, sizeof(mat));
    mat[0][0] = 1.0;
    inv2g = 0.5 / g;
    i = 1;
    while (i <= l1) {
        t1 = (i > 1) ? ((i - 1) * inv2g * mat[i - 2][0]) : 0.0;
        mat[i][0] = pa * mat[i - 1][0] + t1;
        i = i + 1;
    }
    j = 1;
    while (j <= l2) {
        t2 = (j > 1) ? ((j - 1) * inv2g * mat[0][j - 2]) : 0.0;
        mat[0][j] = pb * mat[0][j - 1] + t2;
        i = 1;
        while (i <= l1) {
            t1 = (i > 1) ? ((i - 1) * inv2g * mat[i - 2][j]) : 0.0;
            mat[i][j] = pa * mat[i - 1][j] + t1
                        + j * inv2g * mat[i - 1][j - 1];
            i = i + 1;
        }
        j = j + 1;
    }
    return mat[l1][l2];
}

static double ov_prim(
    double a, const double ca[3], const int la[3],
    double b, const double cb[3], const int lb[3])
{
    double g;
    double d2;
    double p[3];
    double df;
    double pre;
    int d;
    g = a + b;
    d2 = 0.0;
    d = 0;
    while (d < 3) {
        df = ca[d] - cb[d];
        d2 = d2 + df * df;
        p[d] = (a * ca[d] + b * cb[d]) / g;
        d = d + 1;
    }
    pre = pow(MVFF_PI / g, 1.5) * exp(-a * b * d2 / g);
    return pre
        * ov1d(la[0], lb[0], p[0] - ca[0], p[0] - cb[0], g)
        * ov1d(la[1], lb[1], p[1] - ca[1], p[1] - cb[1], g)
        * ov1d(la[2], lb[2], p[2] - ca[2], p[2] - cb[2], g);
}

static double kin_prim(
    double a, const double ca[3], const int la[3],
    double b, const double cb[3], const int lb[3])
{
    double val;
    int d;
    int lp[3];
    int lm[3];
    int lsum;
    lsum = lb[0] + lb[1] + lb[2];
    val = b * (2 * lsum + 3) * ov_prim(a, ca, la, b, cb, lb);
    d = 0;
    while (d < 3) {
        lp[0] = lb[0];
        lp[1] = lb[1];
        lp[2] = lb[2];
        lp[d] = lp[d] + 2;
        val = val - 2.0 * b * b * ov_prim(a, ca, la, b, cb, lp);
        if (lb[d] >= 2) {
            lm[0] = lb[0];
            lm[1] = lb[1];
            lm[2] = lb[2];
            lm[d] = lm[d] - 2;
            val = val - 0.5 * lb[d] * (lb[d] - 1)
                        * ov_prim(a, ca, la, b, cb, lm);
        }
        d = d + 1;
    }
    return val;
}

static double dip_prim(
    double a, const double ca[3], const int la[3],
    double b, const double cb[3], const int lb[3], int dir)
{
    int lp[3];
    lp[0] = lb[0];
    lp[1] = lb[1];
    lp[2] = lb[2];
    lp[dir] = lp[dir] + 1;
    return ov_prim(a, ca, la, b, cb, lp)
           + cb[dir] * ov_prim(a, ca, la, b, cb, lb);
}

static int first_pos_axis(const int l[3]) {
    int ax;
    ax = -1;
    if (l[0] > 0) {
        ax = 0;
    } else if (l[1] > 0) {
        ax = 1;
    } else if (l[2] > 0) {
        ax = 2;
    }
    return ax;
}

static double nuc_vrr(
    const NucCtx *ctx, const int la[3], const int lb[3], int m)
{
    int d;
    int l1[3];
    int l2[3];
    int lb1[3];
    double res;
    d = first_pos_axis(la);
    if (d >= 0) {
        memcpy(l1, la, sizeof(l1));
        l1[d] = l1[d] - 1;
        res = ctx->pa[d] * nuc_vrr(ctx, l1, lb, m)
              - ctx->pc[d] * nuc_vrr(ctx, l1, lb, m + 1);
        if (l1[d] > 0) {
            memcpy(l2, l1, sizeof(l2));
            l2[d] = l2[d] - 1;
            res = res + l1[d] * ctx->inv2g
                  * (nuc_vrr(ctx, l2, lb, m)
                     - nuc_vrr(ctx, l2, lb, m + 1));
        }
        if (lb[d] > 0) {
            memcpy(lb1, lb, sizeof(lb1));
            lb1[d] = lb1[d] - 1;
            res = res + lb[d] * ctx->inv2g
                  * (nuc_vrr(ctx, l1, lb1, m)
                     - nuc_vrr(ctx, l1, lb1, m + 1));
        }
    } else {
        d = first_pos_axis(lb);
        if (d >= 0) {
            memcpy(l1, lb, sizeof(l1));
            l1[d] = l1[d] - 1;
            res = ctx->pb[d] * nuc_vrr(ctx, la, l1, m)
                  - ctx->pc[d] * nuc_vrr(ctx, la, l1, m + 1);
            if (l1[d] > 0) {
                memcpy(l2, l1, sizeof(l2));
                l2[d] = l2[d] - 1;
                res = res + l1[d] * ctx->inv2g
                      * (nuc_vrr(ctx, la, l2, m)
                         - nuc_vrr(ctx, la, l2, m + 1));
            }
        } else {
            res = ctx->fm[m];
        }
    }
    return res;
}

static double nuc_prim(
    double a, const double ca[3], const int la[3],
    double b, const double cb[3], const int lb[3],
    const double cc[3])
{
    NucCtx ctx;
    double g;
    double d2;
    double pc2;
    double p[3];
    double df;
    double pre;
    int d;
    int m;
    int ltot;
    g = a + b;
    d2 = 0.0;
    pc2 = 0.0;
    d = 0;
    while (d < 3) {
        df = ca[d] - cb[d];
        d2 = d2 + df * df;
        p[d] = (a * ca[d] + b * cb[d]) / g;
        ctx.pa[d] = p[d] - ca[d];
        ctx.pb[d] = p[d] - cb[d];
        ctx.pc[d] = p[d] - cc[d];
        pc2 = pc2 + ctx.pc[d] * ctx.pc[d];
        d = d + 1;
    }
    ctx.inv2g = 0.5 / g;
    pre = (2.0 * MVFF_PI / g) * exp(-a * b * d2 / g);
    ltot = la[0] + la[1] + la[2] + lb[0] + lb[1] + lb[2];
    boys_table(ltot, g * pc2, ctx.fm);
    m = 0;
    while (m <= ltot) {
        ctx.fm[m] = pre * ctx.fm[m];
        m = m + 1;
    }
    return nuc_vrr(&ctx, la, lb, 0);
}

static double eri_vrr(
    const EriCtx *c, const int la[3], const int lb[3],
    const int lc[3], const int ld[3], int m);

static double eri_step_a(
    const EriCtx *c, const int la[3], const int lb[3],
    const int lc[3], const int ld[3], int m, int d)
{
    int a1[3];
    int t[3];
    double v;
    memcpy(a1, la, sizeof(a1));
    a1[d] = a1[d] - 1;
    v = c->pa[d] * eri_vrr(c, a1, lb, lc, ld, m)
        + c->wp[d] * eri_vrr(c, a1, lb, lc, ld, m + 1);
    if (a1[d] > 0) {
        memcpy(t, a1, sizeof(t));
        t[d] = t[d] - 1;
        v = v + a1[d] * c->inv2p
            * (eri_vrr(c, t, lb, lc, ld, m)
               - c->rp * eri_vrr(c, t, lb, lc, ld, m + 1));
    }
    if (lb[d] > 0) {
        memcpy(t, lb, sizeof(t));
        t[d] = t[d] - 1;
        v = v + lb[d] * c->inv2p
            * (eri_vrr(c, a1, t, lc, ld, m)
               - c->rp * eri_vrr(c, a1, t, lc, ld, m + 1));
    }
    if (lc[d] > 0) {
        memcpy(t, lc, sizeof(t));
        t[d] = t[d] - 1;
        v = v + lc[d] * c->inv2pq * eri_vrr(c, a1, lb, t, ld, m + 1);
    }
    if (ld[d] > 0) {
        memcpy(t, ld, sizeof(t));
        t[d] = t[d] - 1;
        v = v + ld[d] * c->inv2pq * eri_vrr(c, a1, lb, lc, t, m + 1);
    }
    return v;
}

static double eri_step_b(
    const EriCtx *c, const int la[3], const int lb[3],
    const int lc[3], const int ld[3], int m, int d)
{
    int b1[3];
    int t[3];
    double v;
    memcpy(b1, lb, sizeof(b1));
    b1[d] = b1[d] - 1;
    v = c->pb[d] * eri_vrr(c, la, b1, lc, ld, m)
        + c->wp[d] * eri_vrr(c, la, b1, lc, ld, m + 1);
    if (b1[d] > 0) {
        memcpy(t, b1, sizeof(t));
        t[d] = t[d] - 1;
        v = v + b1[d] * c->inv2p
            * (eri_vrr(c, la, t, lc, ld, m)
               - c->rp * eri_vrr(c, la, t, lc, ld, m + 1));
    }
    if (lc[d] > 0) {
        memcpy(t, lc, sizeof(t));
        t[d] = t[d] - 1;
        v = v + lc[d] * c->inv2pq * eri_vrr(c, la, b1, t, ld, m + 1);
    }
    if (ld[d] > 0) {
        memcpy(t, ld, sizeof(t));
        t[d] = t[d] - 1;
        v = v + ld[d] * c->inv2pq * eri_vrr(c, la, b1, lc, t, m + 1);
    }
    return v;
}

static double eri_step_cd(
    const EriCtx *c, const int la[3], const int lb[3],
    const int lc[3], const int ld[3], int m, int d, int is_c)
{
    int x1[3];
    int t[3];
    double v;
    if (is_c) {
        memcpy(x1, lc, sizeof(x1));
        x1[d] = x1[d] - 1;
        v = c->qc[d] * eri_vrr(c, la, lb, x1, ld, m)
            + c->wq[d] * eri_vrr(c, la, lb, x1, ld, m + 1);
        if (x1[d] > 0) {
            memcpy(t, x1, sizeof(t));
            t[d] = t[d] - 1;
            v = v + x1[d] * c->inv2q
                * (eri_vrr(c, la, lb, t, ld, m)
                   - c->rq * eri_vrr(c, la, lb, t, ld, m + 1));
        }
        if (ld[d] > 0) {
            memcpy(t, ld, sizeof(t));
            t[d] = t[d] - 1;
            v = v + ld[d] * c->inv2q
                * (eri_vrr(c, la, lb, x1, t, m)
                   - c->rq * eri_vrr(c, la, lb, x1, t, m + 1));
        }
    } else {
        memcpy(x1, ld, sizeof(x1));
        x1[d] = x1[d] - 1;
        v = c->qd[d] * eri_vrr(c, la, lb, lc, x1, m)
            + c->wq[d] * eri_vrr(c, la, lb, lc, x1, m + 1);
        if (x1[d] > 0) {
            memcpy(t, x1, sizeof(t));
            t[d] = t[d] - 1;
            v = v + x1[d] * c->inv2q
                * (eri_vrr(c, la, lb, lc, t, m)
                   - c->rq * eri_vrr(c, la, lb, lc, t, m + 1));
        }
    }
    return v;
}

static double eri_vrr(
    const EriCtx *c, const int la[3], const int lb[3],
    const int lc[3], const int ld[3], int m)
{
    int d;
    double res;
    d = first_pos_axis(la);
    if (d >= 0) {
        res = eri_step_a(c, la, lb, lc, ld, m, d);
    } else {
        d = first_pos_axis(lb);
        if (d >= 0) {
            res = eri_step_b(c, la, lb, lc, ld, m, d);
        } else {
            d = first_pos_axis(lc);
            if (d >= 0) {
                res = eri_step_cd(c, la, lb, lc, ld, m, d, 1);
            } else {
                d = first_pos_axis(ld);
                if (d >= 0) {
                    res = eri_step_cd(c, la, lb, lc, ld, m, d, 0);
                } else {
                    res = c->fm[m];
                }
            }
        }
    }
    return res;
}

double mvff_eri_prim(
    double a, const double ca[3], const int la[3],
    double b, const double cb[3], const int lb[3],
    double cc, const double cd_c[3], const int lc[3],
    double dd, const double cd_d[3], const int ld[3])
{
    EriCtx ctx;
    double p;
    double q;
    double alpha;
    double ab2;
    double cd2;
    double pq2;
    double vp[3];
    double vq[3];
    double vw[3];
    double pre;
    double res;
    int d;
    int ltot;
    int m;
    p = a + b;
    q = cc + dd;
    alpha = p * q / (p + q);
    ab2 = 0.0;
    cd2 = 0.0;
    pq2 = 0.0;
    d = 0;
    while (d < 3) {
        double dab;
        double dcd;
        double dpq;
        dab = ca[d] - cb[d];
        dcd = cd_c[d] - cd_d[d];
        ab2 = ab2 + dab * dab;
        cd2 = cd2 + dcd * dcd;
        vp[d] = (a * ca[d] + b * cb[d]) / p;
        vq[d] = (cc * cd_c[d] + dd * cd_d[d]) / q;
        vw[d] = (p * vp[d] + q * vq[d]) / (p + q);
        dpq = vp[d] - vq[d];
        pq2 = pq2 + dpq * dpq;
        ctx.pa[d] = vp[d] - ca[d];
        ctx.pb[d] = vp[d] - cb[d];
        ctx.qc[d] = vq[d] - cd_c[d];
        ctx.qd[d] = vq[d] - cd_d[d];
        ctx.wp[d] = vw[d] - vp[d];
        ctx.wq[d] = vw[d] - vq[d];
        d = d + 1;
    }
    ctx.inv2p = 0.5 / p;
    ctx.inv2q = 0.5 / q;
    ctx.inv2pq = 0.5 / (p + q);
    ctx.rp = alpha / p;
    ctx.rq = alpha / q;
    pre = 34.986836655249725693 / (p * q * sqrt(p + q))
          * exp(-a * b * ab2 / p - cc * dd * cd2 / q);
    if (pre < 1e-16) {
        res = 0.0;
    } else {
        ltot = la[0] + la[1] + la[2] + lb[0] + lb[1] + lb[2]
               + lc[0] + lc[1] + lc[2] + ld[0] + ld[1] + ld[2];
        boys_table(ltot, alpha * pq2, ctx.fm);
        m = 0;
        while (m <= ltot) {
            ctx.fm[m] = pre * ctx.fm[m];
            m = m + 1;
        }
        res = eri_vrr(&ctx, la, lb, lc, ld, 0);
    }
    return res;
}

static double pair_dist2(const double a[3], const double b[3]) {
    double dx;
    double dy;
    double dz;
    dx = a[0] - b[0];
    dy = a[1] - b[1];
    dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz;
}

static double eri_cbf_kl(
    const MvffBasis *ba, const MvffBasis *bb,
    const MvffBasis *bc, const MvffBasis *bd,
    int i, int j, double cab, double cd2)
{
    double sum;
    int k;
    int l;
    sum = 0.0;
    k = 0;
    while (k < bc->nprim) {
        l = 0;
        while (l < bd->nprim) {
            double ec;
            double ed;
            double kcd;
            ec = bc->expn[k];
            ed = bd->expn[l];
            kcd = exp(-ec * ed * cd2 / (ec + ed));
            if (kcd >= 1e-16) {
                double cc;
                cc = cab * bc->coef[k] * bd->coef[l];
                sum = sum + cc * mvff_eri_prim(
                    ba->expn[i], ba->ctr, ba->ang,
                    bb->expn[j], bb->ctr, bb->ang,
                    ec, bc->ctr, bc->ang,
                    ed, bd->ctr, bd->ang);
            }
            l = l + 1;
        }
        k = k + 1;
    }
    return sum;
}

static double eri_cbf(
    const MvffBasis *ba, const MvffBasis *bb,
    const MvffBasis *bc, const MvffBasis *bd)
{
    double ab2;
    double cd2;
    double sum;
    int i;
    int j;
    ab2 = pair_dist2(ba->ctr, bb->ctr);
    cd2 = pair_dist2(bc->ctr, bd->ctr);
    sum = 0.0;
    i = 0;
    while (i < ba->nprim) {
        j = 0;
        while (j < bb->nprim) {
            double ea;
            double eb;
            double kab;
            ea = ba->expn[i];
            eb = bb->expn[j];
            kab = exp(-ea * eb * ab2 / (ea + eb));
            if (kab >= 1e-16) {
                double cab;
                cab = ba->coef[i] * bb->coef[j];
                sum = sum + eri_cbf_kl(ba, bb, bc, bd,
                                       i, j, cab, cd2);
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return sum;
}

static void add_shell(
    MvffMol *mol, int idx, int nprim,
    const double *ex, const double *co, int l_ang)
{
    static const int p_ang[3][3] = {
        {1, 0, 0}, {0, 1, 0}, {0, 0, 1}
    };
    static const int d_ang[6][3] = {
        {2, 0, 0}, {0, 2, 0}, {0, 0, 2},
        {1, 1, 0}, {1, 0, 1}, {0, 1, 1}
    };
    int nc;
    int c;
    nc = (l_ang == 0) ? 1 : ((l_ang == 1) ? 3 : 6);
    c = 0;
    while (c < nc) {
        MvffBasis *b;
        int p;
        int q;
        double n2;
        double invn;
        b = &mol->bf[mol->nbf];
        mol->nbf = mol->nbf + 1;
        b->atom_idx = idx;
        b->ctr[0] = mol->atoms[idx].x;
        b->ctr[1] = mol->atoms[idx].y;
        b->ctr[2] = mol->atoms[idx].z;
        b->nprim = nprim;
        if (l_ang == 0) {
            b->ang[0] = 0;
            b->ang[1] = 0;
            b->ang[2] = 0;
        } else if (l_ang == 1) {
            b->ang[0] = p_ang[c][0];
            b->ang[1] = p_ang[c][1];
            b->ang[2] = p_ang[c][2];
        } else {
            b->ang[0] = d_ang[c][0];
            b->ang[1] = d_ang[c][1];
            b->ang[2] = d_ang[c][2];
        }
        p = 0;
        while (p < nprim) {
            b->expn[p] = ex[p];
            b->coef[p] = co[p] * prim_norm(
                ex[p], b->ang[0], b->ang[1], b->ang[2]);
            p = p + 1;
        }
        n2 = 0.0;
        p = 0;
        while (p < nprim) {
            q = 0;
            while (q < nprim) {
                n2 = n2 + b->coef[p] * b->coef[q] * ov_prim(
                    b->expn[p], b->ctr, b->ang,
                    b->expn[q], b->ctr, b->ang);
                q = q + 1;
            }
            p = p + 1;
        }
        invn = 1.0 / sqrt(n2);
        p = 0;
        while (p < nprim) {
            b->coef[p] = b->coef[p] * invn;
            p = p + 1;
        }
        c = c + 1;
    }
}

typedef struct {
    int z_num;
    double es1[6];
    double cs1[6];
    double esp[3];
    double cs2[3];
    double cp2[3];
    double e3;
    double ed;
    double ediff;
} HeavyBasis;

static void add_heavy_basis(
    MvffMol *mol, int idx, const HeavyBasis *hb, int add_diff)
{
    double one;
    double e3a[1];
    double eda[1];
    double edfa[1];
    double c1a[1];
    one = 1.0;
    e3a[0] = hb->e3;
    eda[0] = hb->ed;
    edfa[0] = hb->ediff;
    c1a[0] = one;
    add_shell(mol, idx, 6, hb->es1, hb->cs1, 0);
    add_shell(mol, idx, 3, hb->esp, hb->cs2, 0);
    add_shell(mol, idx, 3, hb->esp, hb->cp2, 1);
    add_shell(mol, idx, 1, e3a, c1a, 0);
    add_shell(mol, idx, 1, e3a, c1a, 1);
    add_shell(mol, idx, 1, eda, c1a, 2);
    if (add_diff && hb->ediff > 0.0) {
        add_shell(mol, idx, 1, edfa, c1a, 0);
        add_shell(mol, idx, 1, edfa, c1a, 1);
    }
}

static void add_atom_basis(MvffMol *mol, int idx, int add_diff) {
    static const double h_e1[3] = {
        18.7311370, 2.8253937, 0.6401217
    };
    static const double h_c1[3] = {
        0.03349460, 0.23472695, 0.81375733
    };
    static const double he_e1[3] = {
        38.4216340, 5.7780300, 1.2417740
    };
    static const double he_c1[3] = {
        0.02376600, 0.15467900, 0.46963200
    };
    static const HeavyBasis tbl[6] = {
        {3,
         {642.41892, 96.798515, 22.091121,
          6.2010703, 1.9351177, 0.6367358},
         {0.0021426, 0.0162089, 0.0773156,
          0.2457861, 0.4701890, 0.3454708},
         {2.3249184, 0.6324304, 0.0790534},
         {-0.0350917, -0.1912328, 1.0839878},
         {0.0089415, 0.1410095, 0.9453637},
         0.0285650, 0.20, 0.0074},
        {6,
         {3047.5249, 457.36951, 103.94869,
          29.210155, 9.2866630, 3.1639270},
         {0.0018347, 0.0140373, 0.0688426,
          0.2321844, 0.4679413, 0.3623120},
         {7.8682724, 1.8812885, 0.5442493},
         {-0.1193324, -0.1608542, 1.1434564},
         {0.0689991, 0.3164240, 0.7443083},
         0.1687144, 0.80, 0.0438},
        {7,
         {4173.5110, 627.45790, 142.90210,
          40.234330, 12.820210, 4.3904370},
         {0.0018348, 0.0139950, 0.0685866,
          0.2322409, 0.4690699, 0.3604552},
         {11.626362, 2.7162800, 0.7722180},
         {-0.1149612, -0.1691175, 1.1458519},
         {0.0675797, 0.3239073, 0.7408951},
         0.2120313, 0.80, 0.0639},
        {8,
         {5484.6717, 825.23495, 188.04696,
          52.964500, 16.897570, 5.7996353},
         {0.0018311, 0.0139501, 0.0684451,
          0.2327143, 0.4701929, 0.3585209},
         {15.539616, 3.5999336, 1.0137618},
         {-0.1107775, -0.1480263, 1.1307670},
         {0.0708743, 0.3397528, 0.7271586},
         0.2700058, 0.80, 0.0845},
        {9,
         {7001.7130, 1051.3660, 239.28570,
          67.397450, 21.519960, 7.4031010},
         {0.0018196, 0.0139160, 0.0684053,
          0.2331860, 0.4712670, 0.3566190},
         {20.847953, 4.8083080, 1.3440700},
         {-0.1072578, -0.1308339, 1.1169580},
         {0.0715250, 0.3471510, 0.7191300},
         0.3581514, 0.80, 0.1076},
        {10,
         {8754.2700, 1315.4200, 299.62200,
          84.421200, 26.968400, 9.2869400},
         {0.0018110, 0.0138800, 0.0683400,
          0.2335000, 0.4721000, 0.3551000},
         {27.143000, 6.2630000, 1.7480000},
         {-0.1045000, -0.1180000, 1.1050000},
         {0.0720000, 0.3520000, 0.7130000},
         0.4550000, 0.80, 0.1300}
    };
    int z_val;
    int k;
    double e2[1];
    double ep[1];
    double ed[1];
    double c1[1];
    z_val = mol->atoms[idx].z_nuc;
    c1[0] = 1.0;
    if (z_val == 1) {
        e2[0] = 0.1612778;
        ep[0] = 1.10;
        add_shell(mol, idx, 3, h_e1, h_c1, 0);
        add_shell(mol, idx, 1, e2, c1, 0);
        add_shell(mol, idx, 1, ep, c1, 1);
    } else if (z_val == 2) {
        e2[0] = 0.2979640;
        ep[0] = 1.10;
        add_shell(mol, idx, 3, he_e1, he_c1, 0);
        add_shell(mol, idx, 1, e2, c1, 0);
        add_shell(mol, idx, 1, ep, c1, 1);
        if (add_diff) {
            ed[0] = 0.0820;
            add_shell(mol, idx, 1, ed, c1, 0);
            ed[0] = 0.2500;
            add_shell(mol, idx, 1, ed, c1, 1);
        }
    } else {
        k = 0;
        while (k < 6) {
            if (tbl[k].z_num == z_val) {
                add_heavy_basis(mol, idx, &tbl[k], add_diff);
            }
            k = k + 1;
        }
    }
}

static void fill_one_electron(
    MvffMol *mol, const int *is_ghost)
{
    int n;
    int i;
    int j;
    n = mol->nbf;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            const MvffBasis *ba;
            const MvffBasis *bb;
            double sv;
            double tv;
            double vv;
            double dxv;
            double dyv;
            double dzv;
            int p;
            int q;
            ba = &mol->bf[i];
            bb = &mol->bf[j];
            sv = 0.0;
            tv = 0.0;
            vv = 0.0;
            dxv = 0.0;
            dyv = 0.0;
            dzv = 0.0;
            p = 0;
            while (p < ba->nprim) {
                q = 0;
                while (q < bb->nprim) {
                    double cc;
                    int a;
                    cc = ba->coef[p] * bb->coef[q];
                    sv = sv + cc * ov_prim(
                        ba->expn[p], ba->ctr, ba->ang,
                        bb->expn[q], bb->ctr, bb->ang);
                    tv = tv + cc * kin_prim(
                        ba->expn[p], ba->ctr, ba->ang,
                        bb->expn[q], bb->ctr, bb->ang);
                    dxv = dxv + cc * dip_prim(
                        ba->expn[p], ba->ctr, ba->ang,
                        bb->expn[q], bb->ctr, bb->ang, 0);
                    dyv = dyv + cc * dip_prim(
                        ba->expn[p], ba->ctr, ba->ang,
                        bb->expn[q], bb->ctr, bb->ang, 1);
                    dzv = dzv + cc * dip_prim(
                        ba->expn[p], ba->ctr, ba->ang,
                        bb->expn[q], bb->ctr, bb->ang, 2);
                    a = 0;
                    while (a < mol->natoms) {
                        int ghost;
                        ghost = (is_ghost != NULL) ? is_ghost[a] : 0;
                        if (!ghost) {
                            double cpos[3];
                            cpos[0] = mol->atoms[a].x;
                            cpos[1] = mol->atoms[a].y;
                            cpos[2] = mol->atoms[a].z;
                            vv = vv - (double)mol->atoms[a].z_nuc
                                 * cc * nuc_prim(
                                     ba->expn[p], ba->ctr, ba->ang,
                                     bb->expn[q], bb->ctr, bb->ang,
                                     cpos);
                        }
                        a = a + 1;
                    }
                    q = q + 1;
                }
                p = p + 1;
            }
            mol->s_mat[i * n + j] = sv;
            mol->s_mat[j * n + i] = sv;
            mol->t_mat[i * n + j] = tv;
            mol->t_mat[j * n + i] = tv;
            mol->v_mat[i * n + j] = vv;
            mol->v_mat[j * n + i] = vv;
            mol->h_mat[i * n + j] = tv + vv;
            mol->h_mat[j * n + i] = tv + vv;
            mol->dx_mat[i * n + j] = dxv;
            mol->dx_mat[j * n + i] = dxv;
            mol->dy_mat[i * n + j] = dyv;
            mol->dy_mat[j * n + i] = dyv;
            mol->dz_mat[i * n + j] = dzv;
            mol->dz_mat[j * n + i] = dzv;
            j = j + 1;
        }
        i = i + 1;
    }
}

static void store_eri_sym(
    double *eri, int n, int i, int j, int k, int l, double v)
{
    size_t n2;
    size_t ij;
    size_t ji;
    size_t kl;
    size_t lk;
    n2 = (size_t)n * (size_t)n;
    ij = (size_t)i * (size_t)n + (size_t)j;
    ji = (size_t)j * (size_t)n + (size_t)i;
    kl = (size_t)k * (size_t)n + (size_t)l;
    lk = (size_t)l * (size_t)n + (size_t)k;
    eri[ij * n2 + kl] = v;
    eri[ji * n2 + kl] = v;
    eri[ij * n2 + lk] = v;
    eri[ji * n2 + lk] = v;
    eri[kl * n2 + ij] = v;
    eri[lk * n2 + ij] = v;
    eri[kl * n2 + ji] = v;
    eri[lk * n2 + ji] = v;
}

static void eval_eri_pair_block(
    MvffMol *mol, const double *q_scr, int i, int j)
{
    int n;
    int ij;
    double qij;
    int k;
    int l;
    n = mol->nbf;
    ij = i * n + j;
    qij = q_scr[ij];
    k = 0;
    while (k < n) {
        l = k;
        while (l < n) {
            int kl;
            kl = k * n + l;
            if (ij <= kl && qij * q_scr[kl] >= 1e-11) {
                double v;
                v = eri_cbf(&mol->bf[i], &mol->bf[j],
                            &mol->bf[k], &mol->bf[l]);
                store_eri_sym(mol->eri, n, i, j, k, l, v);
            }
            l = l + 1;
        }
        k = k + 1;
    }
}

void mvff_compute_qscr(const MvffMol *mol, double *q_scr) {
    int n;
    int i;
    int j;
    n = mol->nbf;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            double val;
            double sq;
            val = eri_cbf(&mol->bf[i], &mol->bf[j],
                          &mol->bf[i], &mol->bf[j]);
            sq = (val > 0.0) ? sqrt(val) : 0.0;
            q_scr[i * n + j] = sq;
            q_scr[j * n + i] = sq;
            j = j + 1;
        }
        i = i + 1;
    }
}

static void fill_two_electron(MvffMol *mol) {
    int n;
    size_t n2;
    double *q_scr;
    int i;
    int j;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    q_scr = (double *)calloc(n2, sizeof(double));
    mvff_compute_qscr(mol, q_scr);
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            if (q_scr[i * n + j] >= 1e-12) {
                eval_eri_pair_block(mol, q_scr, i, j);
            }
            j = j + 1;
        }
        i = i + 1;
    }
    free(q_scr);
}

int mvff_count_bf(const MvffMol *mol, int add_diffuse) {
    int cnt;
    int a;
    cnt = 0;
    a = 0;
    while (a < mol->natoms) {
        int z;
        z = mol->atoms[a].z_nuc;
        if (z == 1) {
            cnt = cnt + 5;
        } else if (z == 2) {
            cnt = cnt + (add_diffuse ? 9 : 5);
        } else if (z == 3 || (z >= 6 && z <= 10)) {
            cnt = cnt + (add_diffuse ? 19 : 15);
        }
        a = a + 1;
    }
    return cnt;
}

void mvff_init_mol(MvffMol *mol, int add_diffuse,
                   const int *is_ghost)
{
    int a;
    size_t n2;
    mol->nbf = 0;
    a = 0;
    while (a < mol->natoms) {
        add_atom_basis(mol, a, add_diffuse);
        a = a + 1;
    }
    n2 = (size_t)mol->nbf * (size_t)mol->nbf;
    mol->s_mat = (double *)calloc(n2, sizeof(double));
    mol->t_mat = (double *)calloc(n2, sizeof(double));
    mol->v_mat = (double *)calloc(n2, sizeof(double));
    mol->h_mat = (double *)calloc(n2, sizeof(double));
    mol->dx_mat = (double *)calloc(n2, sizeof(double));
    mol->dy_mat = (double *)calloc(n2, sizeof(double));
    mol->dz_mat = (double *)calloc(n2, sizeof(double));
    mol->eri = (double *)calloc(n2 * n2, sizeof(double));
    fill_one_electron(mol, is_ghost);
    if (is_ghost != NULL) {
        a = 0;
        while (a < mol->natoms) {
            if (is_ghost[a]) {
                mol->atoms[a].z_nuc = 0;
            }
            a = a + 1;
        }
    }
    fill_two_electron(mol);
}

void mvff_alloc_mol_clone(const MvffMol *base, MvffMol *dst) {
    size_t n2;
    *dst = *base;
    n2 = (size_t)base->nbf * (size_t)base->nbf;
    dst->s_mat = (double *)malloc(n2 * sizeof(double));
    dst->t_mat = (double *)malloc(n2 * sizeof(double));
    dst->v_mat = (double *)malloc(n2 * sizeof(double));
    dst->h_mat = (double *)malloc(n2 * sizeof(double));
    dst->dx_mat = (double *)malloc(n2 * sizeof(double));
    dst->dy_mat = (double *)malloc(n2 * sizeof(double));
    dst->dz_mat = (double *)malloc(n2 * sizeof(double));
    dst->eri = (double *)malloc(n2 * n2 * sizeof(double));
}

static void update_1e_pair_shift(
    MvffMol *dst, int i, int j, int hit_ij)
{
    const MvffBasis *ba;
    const MvffBasis *bb;
    int n;
    int p;
    int q;
    double sv;
    double tv;
    double vv;
    double dxv;
    double dyv;
    double dzv;
    n = dst->nbf;
    ba = &dst->bf[i];
    bb = &dst->bf[j];
    sv = 0.0;
    tv = 0.0;
    vv = 0.0;
    dxv = 0.0;
    dyv = 0.0;
    dzv = 0.0;
    p = 0;
    while (p < ba->nprim) {
        q = 0;
        while (q < bb->nprim) {
            double cc;
            int a;
            cc = ba->coef[p] * bb->coef[q];
            if (hit_ij) {
                sv = sv + cc * ov_prim(
                    ba->expn[p], ba->ctr, ba->ang,
                    bb->expn[q], bb->ctr, bb->ang);
                tv = tv + cc * kin_prim(
                    ba->expn[p], ba->ctr, ba->ang,
                    bb->expn[q], bb->ctr, bb->ang);
                dxv = dxv + cc * dip_prim(
                    ba->expn[p], ba->ctr, ba->ang,
                    bb->expn[q], bb->ctr, bb->ang, 0);
                dyv = dyv + cc * dip_prim(
                    ba->expn[p], ba->ctr, ba->ang,
                    bb->expn[q], bb->ctr, bb->ang, 1);
                dzv = dzv + cc * dip_prim(
                    ba->expn[p], ba->ctr, ba->ang,
                    bb->expn[q], bb->ctr, bb->ang, 2);
            }
            a = 0;
            while (a < dst->natoms) {
                double cpos[3];
                cpos[0] = dst->atoms[a].x;
                cpos[1] = dst->atoms[a].y;
                cpos[2] = dst->atoms[a].z;
                vv = vv - (double)dst->atoms[a].z_nuc * cc
                     * nuc_prim(ba->expn[p], ba->ctr, ba->ang,
                                bb->expn[q], bb->ctr, bb->ang,
                                cpos);
                a = a + 1;
            }
            q = q + 1;
        }
        p = p + 1;
    }
    if (hit_ij) {
        dst->s_mat[i * n + j] = sv;
        dst->s_mat[j * n + i] = sv;
        dst->t_mat[i * n + j] = tv;
        dst->t_mat[j * n + i] = tv;
        dst->dx_mat[i * n + j] = dxv;
        dst->dx_mat[j * n + i] = dxv;
        dst->dy_mat[i * n + j] = dyv;
        dst->dy_mat[j * n + i] = dyv;
        dst->dz_mat[i * n + j] = dzv;
        dst->dz_mat[j * n + i] = dzv;
    }
    dst->v_mat[i * n + j] = vv;
    dst->v_mat[j * n + i] = vv;
    dst->h_mat[i * n + j] = dst->t_mat[i * n + j] + vv;
    dst->h_mat[j * n + i] = dst->h_mat[i * n + j];
}

static void update_eri_shift_pair(
    MvffMol *dst, const double *q_scr, int atom_a, int i, int j)
{
    int n;
    int ij;
    int hit_ij;
    double qij;
    int k;
    int l;
    n = dst->nbf;
    ij = i * n + j;
    qij = q_scr[ij];
    hit_ij = (dst->bf[i].atom_idx == atom_a
              || dst->bf[j].atom_idx == atom_a) ? 1 : 0;
    k = 0;
    while (k < n) {
        l = k;
        while (l < n) {
            int kl;
            int hit;
            kl = k * n + l;
            hit = hit_ij || dst->bf[k].atom_idx == atom_a
                  || dst->bf[l].atom_idx == atom_a;
            if (ij <= kl && hit) {
                double v;
                v = 0.0;
                if (qij * q_scr[kl] >= 1e-11) {
                    v = eri_cbf(&dst->bf[i], &dst->bf[j],
                                &dst->bf[k], &dst->bf[l]);
                }
                store_eri_sym(dst->eri, n, i, j, k, l, v);
            }
            l = l + 1;
        }
        k = k + 1;
    }
}

void mvff_update_atom_shift(
    const MvffMol *base, const double *q_base,
    int atom_a, int axis, double delta, MvffMol *dst)
{
    int n;
    size_t n2;
    double *q_cur;
    int i;
    int j;
    n = base->nbf;
    n2 = (size_t)n * (size_t)n;
    memcpy(dst->atoms, base->atoms,
           (size_t)base->natoms * sizeof(MvffAtom));
    memcpy(dst->bf, base->bf, (size_t)n * sizeof(MvffBasis));
    if (axis == 0) {
        dst->atoms[atom_a].x = dst->atoms[atom_a].x + delta;
    } else if (axis == 1) {
        dst->atoms[atom_a].y = dst->atoms[atom_a].y + delta;
    } else {
        dst->atoms[atom_a].z = dst->atoms[atom_a].z + delta;
    }
    i = 0;
    while (i < n) {
        if (dst->bf[i].atom_idx == atom_a) {
            dst->bf[i].ctr[axis] = dst->bf[i].ctr[axis] + delta;
        }
        i = i + 1;
    }
    memcpy(dst->s_mat, base->s_mat, n2 * sizeof(double));
    memcpy(dst->t_mat, base->t_mat, n2 * sizeof(double));
    memcpy(dst->dx_mat, base->dx_mat, n2 * sizeof(double));
    memcpy(dst->dy_mat, base->dy_mat, n2 * sizeof(double));
    memcpy(dst->dz_mat, base->dz_mat, n2 * sizeof(double));
    memcpy(dst->eri, base->eri, n2 * n2 * sizeof(double));
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            int hit_ij;
            hit_ij = (dst->bf[i].atom_idx == atom_a
                      || dst->bf[j].atom_idx == atom_a) ? 1 : 0;
            update_1e_pair_shift(dst, i, j, hit_ij);
            j = j + 1;
        }
        i = i + 1;
    }
    q_cur = (double *)malloc(n2 * sizeof(double));
    memcpy(q_cur, q_base, n2 * sizeof(double));
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            if (dst->bf[i].atom_idx == atom_a
                || dst->bf[j].atom_idx == atom_a) {
                double val;
                double sq;
                val = eri_cbf(&dst->bf[i], &dst->bf[j],
                              &dst->bf[i], &dst->bf[j]);
                sq = (val > 0.0) ? sqrt(val) : 0.0;
                q_cur[i * n + j] = sq;
                q_cur[j * n + i] = sq;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            update_eri_shift_pair(dst, q_cur, atom_a, i, j);
            j = j + 1;
        }
        i = i + 1;
    }
    free(q_cur);
}

void mvff_free_mol(MvffMol *mol) {
    free(mol->s_mat);
    free(mol->t_mat);
    free(mol->v_mat);
    free(mol->h_mat);
    free(mol->dx_mat);
    free(mol->dy_mat);
    free(mol->dz_mat);
    free(mol->eri);
}

double mvff_nuc_rep(const MvffMol *mol) {
    double e;
    int i;
    int j;
    e = 0.0;
    i = 0;
    while (i < mol->natoms) {
        j = i + 1;
        while (j < mol->natoms) {
            double dx;
            double dy;
            double dz;
            double r;
            dx = mol->atoms[i].x - mol->atoms[j].x;
            dy = mol->atoms[i].y - mol->atoms[j].y;
            dz = mol->atoms[i].z - mol->atoms[j].z;
            r = sqrt(dx * dx + dy * dy + dz * dz);
            e = e + (double)(mol->atoms[i].z_nuc * mol->atoms[j].z_nuc)
                    / r;
            j = j + 1;
        }
        i = i + 1;
    }
    return e;
}
