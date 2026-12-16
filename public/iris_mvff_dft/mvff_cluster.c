#include "mvff_types.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int popcnt8(unsigned int x) {
    int c;
    c = 0;
    while (x != 0u) {
        c = c + (int)(x & 1u);
        x = x >> 1;
    }
    return c;
}

static int parity_between(unsigned int mask, int p, int q) {
    int lo;
    int hi;
    unsigned int between;
    int res;
    lo = (p < q) ? p : q;
    hi = (p < q) ? q : p;
    between = mask & (((1u << hi) - 1u) ^ ((1u << (lo + 1)) - 1u));
    res = ((popcnt8(between) & 1) != 0) ? -1 : 1;
    return res;
}

static int parity_before(unsigned int mask, int p) {
    unsigned int below;
    int res;
    below = mask & ((1u << p) - 1u);
    res = ((popcnt8(below) & 1) != 0) ? -1 : 1;
    return res;
}

static void init_ci_space(
    MvffCISpace *sp, int n_act, int n_a, int n_b)
{
    int m;
    int lim;
    sp->n_act = n_act;
    sp->n_a = n_a;
    sp->n_b = n_b;
    sp->na_str = 0;
    sp->nb_str = 0;
    m = 0;
    while (m < 256) {
        sp->a_idx[m] = -1;
        sp->b_idx[m] = -1;
        m = m + 1;
    }
    lim = 1 << n_act;
    m = 0;
    while (m < lim) {
        if (popcnt8((unsigned int)m) == n_a) {
            sp->a_idx[m] = sp->na_str;
            sp->a_str[sp->na_str] = (unsigned int)m;
            sp->na_str = sp->na_str + 1;
        }
        if (popcnt8((unsigned int)m) == n_b) {
            sp->b_idx[m] = sp->nb_str;
            sp->b_str[sp->nb_str] = (unsigned int)m;
            sp->nb_str = sp->nb_str + 1;
        }
        m = m + 1;
    }
    sp->ndet = sp->na_str * sp->nb_str;
}

static double det_pair_h(
    int na, int p, int q, int oa, int ob,
    unsigned int ma, unsigned int mb, const double *gact)
{
    int qa;
    int qb;
    double jv;
    double kv;
    double d;
    qa = (int)((ma >> q) & 1u);
    qb = (int)((mb >> q) & 1u);
    jv = gact[((p * na + p) * na + q) * na + q];
    kv = gact[((p * na + q) * na + q) * na + p];
    d = 0.0;
    if (oa && qa) {
        d = d + (jv - kv);
    }
    if (ob && qb) {
        d = d + (jv - kv);
    }
    if (oa && qb) {
        d = d + jv;
    }
    if (ob && qa) {
        d = d + jv;
    }
    return d;
}

static double det_diag_h(
    int na, unsigned int ma, unsigned int mb,
    const double *heff, const double *gact)
{
    double hd;
    int p;
    int q;
    hd = 0.0;
    p = 0;
    while (p < na) {
        int oa;
        int ob;
        oa = (int)((ma >> p) & 1u);
        ob = (int)((mb >> p) & 1u);
        if (oa) {
            hd = hd + heff[p * na + p];
        }
        if (ob) {
            hd = hd + heff[p * na + p];
        }
        if (oa && ob) {
            hd = hd + gact[((p * na + p) * na + p) * na + p];
        }
        q = p + 1;
        while (q < na) {
            hd = hd + det_pair_h(na, p, q, oa, ob, ma, mb, gact);
            q = q + 1;
        }
        p = p + 1;
    }
    return hd;
}

static void add_s2_offdiag(
    const MvffCISpace *sp, unsigned int ma, unsigned int mb,
    double coeff, double spin_pen, double *hv, double *s2v)
{
    int na;
    int nb;
    int p;
    int q;
    na = sp->n_act;
    nb = sp->nb_str;
    p = 0;
    while (p < na) {
        int p_ok;
        p_ok = (((ma >> p) & 1u) == 0u) && (((mb >> p) & 1u) != 0u);
        if (p_ok) {
            q = 0;
            while (q < na) {
                int q_ok;
                q_ok = (q != p) && (((ma >> q) & 1u) != 0u)
                       && (((mb >> q) & 1u) == 0u);
                if (q_ok) {
                    unsigned int ma2;
                    unsigned int mb2;
                    int jdx;
                    double val;
                    ma2 = (ma ^ (1u << q)) | (1u << p);
                    mb2 = (mb ^ (1u << p)) | (1u << q);
                    jdx = sp->a_idx[ma2] * nb + sp->b_idx[mb2];
                    val = -(double)(parity_between(ma, p, q)
                                    * parity_between(mb, p, q)) * coeff;
                    if (s2v != NULL) {
                        s2v[jdx] = s2v[jdx] + val;
                    }
                    if (spin_pen > 0.0) {
                        hv[jdx] = hv[jdx] + spin_pen * val;
                    }
                }
                q = q + 1;
            }
        }
        p = p + 1;
    }
}

static void add_single_exc(
    const MvffCISpace *sp, const double *heff, const double *gact,
    unsigned int m_same, unsigned int m_opp, int idx_other,
    int is_alpha, double coeff, double *hv)
{
    int na;
    int nb;
    int q;
    int p;
    int r;
    na = sp->n_act;
    nb = sp->nb_str;
    q = 0;
    while (q < na) {
        if (((m_same >> q) & 1u) != 0u) {
            p = 0;
            while (p < na) {
                if (((m_same >> p) & 1u) == 0u) {
                    unsigned int m2;
                    int jpos;
                    int sgn;
                    double me;
                    m2 = (m_same ^ (1u << q)) | (1u << p);
                    sgn = parity_between(m_same, p, q);
                    me = heff[p * na + q];
                    r = 0;
                    while (r < na) {
                        if (r != q && (((m_same >> r) & 1u) != 0u)) {
                            int ix1;
                            int ix2;
                            ix1 = ((p * na + q) * na + r) * na + r;
                            ix2 = ((p * na + r) * na + r) * na + q;
                            me = me + gact[ix1] - gact[ix2];
                        }
                        if (((m_opp >> r) & 1u) != 0u) {
                            int ix3;
                            ix3 = ((p * na + q) * na + r) * na + r;
                            me = me + gact[ix3];
                        }
                        r = r + 1;
                    }
                    if (is_alpha) {
                        jpos = sp->a_idx[m2] * nb + idx_other;
                    } else {
                        jpos = idx_other * nb + sp->b_idx[m2];
                    }
                    hv[jpos] = hv[jpos] + (double)sgn * me * coeff;
                }
                p = p + 1;
            }
        }
        q = q + 1;
    }
}

static void add_double_same(
    const MvffCISpace *sp, const double *gact, unsigned int mask,
    int idx_other, int is_alpha, double coeff, double *hv)
{
    int na;
    int nb;
    int q1;
    int q2;
    int p1;
    int p2;
    na = sp->n_act;
    nb = sp->nb_str;
    q1 = 0;
    while (q1 < na) {
        if (((mask >> q1) & 1u) != 0u) {
            q2 = q1 + 1;
            while (q2 < na) {
                if (((mask >> q2) & 1u) != 0u) {
                    unsigned int m_rem;
                    int s_rem;
                    m_rem = mask ^ (1u << q1) ^ (1u << q2);
                    s_rem = parity_before(mask, q1)
                            * parity_before(mask ^ (1u << q1), q2);
                    p1 = 0;
                    while (p1 < na) {
                        if (((mask >> p1) & 1u) == 0u) {
                            p2 = p1 + 1;
                            while (p2 < na) {
                                if (((mask >> p2) & 1u) == 0u) {
                                    unsigned int m1;
                                    unsigned int m2;
                                    int s_add;
                                    int jpos;
                                    double me;
                                    m1 = m_rem | (1u << p2);
                                    m2 = m1 | (1u << p1);
                                    s_add = parity_before(m_rem, p2)
                                            * parity_before(m1, p1);
                                    me = gact[((p1 * na + q1) * na
                                               + p2) * na + q2]
                                       - gact[((p1 * na + q2) * na
                                               + p2) * na + q1];
                                    if (is_alpha) {
                                        jpos = sp->a_idx[m2] * nb
                                               + idx_other;
                                    } else {
                                        jpos = idx_other * nb
                                               + sp->b_idx[m2];
                                    }
                                    hv[jpos] = hv[jpos]
                                        + (double)(s_rem * s_add)
                                          * me * coeff;
                                }
                                p2 = p2 + 1;
                            }
                        }
                        p1 = p1 + 1;
                    }
                }
                q2 = q2 + 1;
            }
        }
        q1 = q1 + 1;
    }
}

static void add_double_ab(
    const MvffCISpace *sp, const double *gact,
    unsigned int ma, unsigned int mb, double coeff, double *hv)
{
    int na;
    int nb;
    int qa;
    int pa;
    int qb;
    int pb;
    na = sp->n_act;
    nb = sp->nb_str;
    qa = 0;
    while (qa < na) {
        if (((ma >> qa) & 1u) != 0u) {
            pa = 0;
            while (pa < na) {
                if (((ma >> pa) & 1u) == 0u) {
                    unsigned int ma2;
                    int ja;
                    int sa;
                    ma2 = (ma ^ (1u << qa)) | (1u << pa);
                    ja = sp->a_idx[ma2];
                    sa = parity_between(ma, pa, qa);
                    qb = 0;
                    while (qb < na) {
                        if (((mb >> qb) & 1u) != 0u) {
                            pb = 0;
                            while (pb < na) {
                                if (((mb >> pb) & 1u) == 0u) {
                                    unsigned int mb2;
                                    int jb;
                                    int sb;
                                    double me;
                                    mb2 = (mb ^ (1u << qb))
                                          | (1u << pb);
                                    jb = sp->b_idx[mb2];
                                    sb = parity_between(mb, pb, qb);
                                    me = gact[((pa * na + qa) * na
                                               + pb) * na + qb];
                                    hv[ja * nb + jb] =
                                        hv[ja * nb + jb]
                                        + (double)(sa * sb)
                                          * me * coeff;
                                }
                                pb = pb + 1;
                            }
                        }
                        qb = qb + 1;
                    }
                }
                pa = pa + 1;
            }
        }
        qa = qa + 1;
    }
}

static double det_s2_diag(
    const MvffCISpace *sp, unsigned int ma, unsigned int mb)
{
    double sz;
    double s2d;
    int p;
    sz = 0.5 * (double)(sp->n_a - sp->n_b);
    s2d = sz * (sz + 1.0) + (double)sp->n_b;
    p = 0;
    while (p < sp->n_act) {
        if ((((ma >> p) & 1u) != 0u) && (((mb >> p) & 1u) != 0u)) {
            s2d = s2d - 1.0;
        }
        p = p + 1;
    }
    return s2d;
}

static void apply_det_contrib(
    const MvffCISpace *sp, const double *heff, const double *gact,
    double spin_pen, double target_s2, int ia, int ib,
    double coeff, double *hv, double *s2v)
{
    unsigned int ma;
    unsigned int mb;
    int idx;
    double hd;
    double s2d;
    ma = sp->a_str[ia];
    mb = sp->b_str[ib];
    idx = ia * sp->nb_str + ib;
    hd = det_diag_h(sp->n_act, ma, mb, heff, gact);
    hv[idx] = hv[idx] + hd * coeff;
    s2d = det_s2_diag(sp, ma, mb);
    if (s2v != NULL) {
        s2v[idx] = s2v[idx] + s2d * coeff;
    }
    if (spin_pen > 0.0) {
        hv[idx] = hv[idx] + spin_pen * (s2d - target_s2) * coeff;
    }
    if (s2v != NULL || spin_pen > 0.0) {
        add_s2_offdiag(sp, ma, mb, coeff, spin_pen, hv, s2v);
    }
    add_single_exc(sp, heff, gact, ma, mb, ib, 1, coeff, hv);
    add_single_exc(sp, heff, gact, mb, ma, ia, 0, coeff, hv);
    add_double_same(sp, gact, ma, ib, 1, coeff, hv);
    add_double_same(sp, gact, mb, ia, 0, coeff, hv);
    add_double_ab(sp, gact, ma, mb, coeff, hv);
}

static void apply_h_s2(
    const MvffCISpace *sp, const double *heff, const double *gact,
    double spin_pen, double target_s2,
    const double *v, double *hv, double *s2v)
{
    int ia;
    int ib;
    memset(hv, 0, (size_t)sp->ndet * sizeof(double));
    if (s2v != NULL) {
        memset(s2v, 0, (size_t)sp->ndet * sizeof(double));
    }
    ia = 0;
    while (ia < sp->na_str) {
        ib = 0;
        while (ib < sp->nb_str) {
            double coeff;
            coeff = v[ia * sp->nb_str + ib];
            if (fabs(coeff) >= 1e-15) {
                apply_det_contrib(sp, heff, gact, spin_pen, target_s2,
                                  ia, ib, coeff, hv, s2v);
            }
            ib = ib + 1;
        }
        ia = ia + 1;
    }
}

static double solve_ci_dense(
    const MvffCISpace *sp, const double *heff, const double *gact,
    double spin_pen, double target_s2, double *c_out, double *s2_out)
{
    int nd;
    double *hfull;
    double *ev;
    double *vfull;
    double *ej;
    double *hej;
    double *s2v;
    double e_ex;
    double s2_ex;
    int i;
    int j;
    nd = sp->ndet;
    hfull = (double *)calloc((size_t)nd * (size_t)nd, sizeof(double));
    ev = (double *)calloc((size_t)nd, sizeof(double));
    vfull = (double *)calloc((size_t)nd * (size_t)nd, sizeof(double));
    ej = (double *)calloc((size_t)nd, sizeof(double));
    hej = (double *)calloc((size_t)nd, sizeof(double));
    s2v = (double *)calloc((size_t)nd, sizeof(double));
    j = 0;
    while (j < nd) {
        memset(ej, 0, (size_t)nd * sizeof(double));
        ej[j] = 1.0;
        apply_h_s2(sp, heff, gact, spin_pen, target_s2, ej, hej, NULL);
        i = 0;
        while (i < nd) {
            hfull[i * nd + j] = hej[i];
            i = i + 1;
        }
        j = j + 1;
    }
    mvff_jacobi(nd, hfull, ev, vfull);
    i = 0;
    while (i < nd) {
        c_out[i] = vfull[i * nd + 0];
        i = i + 1;
    }
    apply_h_s2(sp, heff, gact, 0.0, 0.0, c_out, hej, s2v);
    e_ex = 0.0;
    s2_ex = 0.0;
    i = 0;
    while (i < nd) {
        e_ex = e_ex + c_out[i] * hej[i];
        s2_ex = s2_ex + c_out[i] * s2v[i];
        i = i + 1;
    }
    if (s2_out != NULL) {
        *s2_out = s2_ex;
    }
    free(hfull);
    free(ev);
    free(vfull);
    free(ej);
    free(hej);
    free(s2v);
    return e_ex;
}

static void build_ci_diag(
    const MvffCISpace *sp, const double *heff, const double *gact,
    double spin_pen, double target_s2, double *diag, int *best_d)
{
    int ia;
    int ib;
    int na;
    double sz;
    na = sp->n_act;
    sz = 0.5 * (double)(sp->n_a - sp->n_b);
    *best_d = 0;
    ia = 0;
    while (ia < sp->na_str) {
        unsigned int ma;
        ma = sp->a_str[ia];
        ib = 0;
        while (ib < sp->nb_str) {
            unsigned int mb;
            int idx;
            double s2d;
            int p;
            mb = sp->b_str[ib];
            idx = ia * sp->nb_str + ib;
            s2d = sz * (sz + 1.0) + (double)sp->n_b;
            p = 0;
            while (p < na) {
                if ((((ma >> p) & 1u) != 0u)
                    && (((mb >> p) & 1u) != 0u)) {
                    s2d = s2d - 1.0;
                }
                p = p + 1;
            }
            diag[idx] = det_diag_h(na, ma, mb, heff, gact)
                        + spin_pen * (s2d - target_s2);
            if (diag[idx] < diag[*best_d]) {
                *best_d = idx;
            }
            ib = ib + 1;
        }
        ia = ia + 1;
    }
}

static int gram_schmidt_add(
    int nd, int m, double *bmat, double *tvec)
{
    int pass;
    int k;
    int r;
    double tn;
    int ok;
    pass = 0;
    while (pass < 2) {
        k = 0;
        while (k < m) {
            double dot;
            dot = 0.0;
            r = 0;
            while (r < nd) {
                dot = dot + bmat[k * nd + r] * tvec[r];
                r = r + 1;
            }
            r = 0;
            while (r < nd) {
                tvec[r] = tvec[r] - dot * bmat[k * nd + r];
                r = r + 1;
            }
            k = k + 1;
        }
        pass = pass + 1;
    }
    tn = 0.0;
    r = 0;
    while (r < nd) {
        tn = tn + tvec[r] * tvec[r];
        r = r + 1;
    }
    tn = sqrt(tn);
    ok = (tn >= 1e-12) ? 1 : 0;
    if (ok) {
        r = 0;
        while (r < nd) {
            bmat[m * nd + r] = tvec[r] / tn;
            r = r + 1;
        }
    }
    return ok;
}

static int init_davidson_guess(
    int nd, int best_d, const double *diag, const double *c_out,
    double *bmat)
{
    double cnorm;
    int i;
    int m;
    cnorm = 0.0;
    i = 0;
    while (i < nd) {
        cnorm = cnorm + c_out[i] * c_out[i];
        i = i + 1;
    }
    if (cnorm > 0.5) {
        double inv;
        inv = 1.0 / sqrt(cnorm);
        i = 0;
        while (i < nd) {
            bmat[i] = c_out[i] * inv;
            i = i + 1;
        }
        m = 1;
    } else {
        int sec;
        bmat[best_d] = 1.0;
        sec = (best_d == 0) ? 1 : 0;
        i = 0;
        while (i < nd) {
            if (i != best_d && diag[i] < diag[sec]) {
                sec = i;
            }
            i = i + 1;
        }
        bmat[nd + sec] = 1.0;
        m = 2;
    }
    return m;
}

static double davidson_subspace_res(
    int nd, int m, const double *bmat, const double *hb,
    double *hsub, double *wsub, double *vsub,
    double *c_out, double *res, double *e0_out)
{
    int i;
    int j;
    int r;
    double e0;
    double rnorm;
    i = 0;
    while (i < m) {
        j = i;
        while (j < m) {
            double s;
            s = 0.0;
            r = 0;
            while (r < nd) {
                s = s + bmat[i * nd + r] * hb[j * nd + r];
                r = r + 1;
            }
            hsub[i * m + j] = s;
            hsub[j * m + i] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    mvff_jacobi(m, hsub, wsub, vsub);
    e0 = wsub[0];
    *e0_out = e0;
    memset(c_out, 0, (size_t)nd * sizeof(double));
    memset(res, 0, (size_t)nd * sizeof(double));
    i = 0;
    while (i < m) {
        double ck;
        ck = vsub[i * m + 0];
        r = 0;
        while (r < nd) {
            c_out[r] = c_out[r] + ck * bmat[i * nd + r];
            res[r] = res[r] + ck * (hb[i * nd + r]
                                    - e0 * bmat[i * nd + r]);
            r = r + 1;
        }
        i = i + 1;
    }
    rnorm = 0.0;
    r = 0;
    while (r < nd) {
        rnorm = rnorm + res[r] * res[r];
        r = r + 1;
    }
    return sqrt(rnorm);
}

static void precond_davidson_res(
    int nd, const double *diag, double e0, double *res)
{
    int r;
    r = 0;
    while (r < nd) {
        double den;
        den = diag[r] - e0;
        if (fabs(den) < 0.05) {
            den = (den >= 0.0) ? 0.05 : -0.05;
        }
        res[r] = -res[r] / den;
        r = r + 1;
    }
}

static double eval_ci_expectation(
    const MvffCISpace *sp, const double *heff, const double *gact,
    const double *c_out, double *s2_out)
{
    int nd;
    int r;
    double *hv;
    double *s2v;
    double e_ex;
    double s2_ex;
    nd = sp->ndet;
    hv = (double *)calloc((size_t)nd, sizeof(double));
    s2v = (double *)calloc((size_t)nd, sizeof(double));
    apply_h_s2(sp, heff, gact, 0.0, 0.0, c_out, hv, s2v);
    e_ex = 0.0;
    s2_ex = 0.0;
    r = 0;
    while (r < nd) {
        e_ex = e_ex + c_out[r] * hv[r];
        s2_ex = s2_ex + c_out[r] * s2v[r];
        r = r + 1;
    }
    if (s2_out != NULL) {
        *s2_out = s2_ex;
    }
    free(hv);
    free(s2v);
    return e_ex;
}

static double solve_ci_davidson(
    const MvffCISpace *sp, const double *heff, const double *gact,
    double spin_pen, double target_s2, double *c_out, double *s2_out)
{
    double e_ex;
    int nd;
    nd = sp->ndet;
    if (nd <= 64) {
        e_ex = solve_ci_dense(sp, heff, gact, spin_pen, target_s2,
                              c_out, s2_out);
    } else {
        double diag[MVFF_MAX_DET];
        int best_d;
        int maxsub;
        int m;
        int it;
        int i;
        double *bmat;
        double *hb;
        double *hsub;
        double *vsub;
        double *wsub;
        double *res;
        build_ci_diag(sp, heff, gact, spin_pen, target_s2,
                      diag, &best_d);
        maxsub = 24;
        bmat = (double *)calloc((size_t)maxsub * (size_t)nd,
                                sizeof(double));
        hb = (double *)calloc((size_t)maxsub * (size_t)nd,
                              sizeof(double));
        hsub = (double *)calloc((size_t)maxsub * (size_t)maxsub,
                                sizeof(double));
        vsub = (double *)calloc((size_t)maxsub * (size_t)maxsub,
                                sizeof(double));
        wsub = (double *)calloc((size_t)maxsub, sizeof(double));
        res = (double *)calloc((size_t)nd, sizeof(double));
        m = init_davidson_guess(nd, best_d, diag, c_out, bmat);
        i = 0;
        while (i < m) {
            apply_h_s2(sp, heff, gact, spin_pen, target_s2,
                       &bmat[i * nd], &hb[i * nd], NULL);
            i = i + 1;
        }
        it = 0;
        while (it < 60) {
            double e0;
            double rnorm;
            rnorm = davidson_subspace_res(
                nd, m, bmat, hb, hsub, wsub, vsub, c_out, res, &e0);
            if (rnorm < 1e-9 || m >= nd) {
                it = 60;
            } else {
                precond_davidson_res(nd, diag, e0, res);
                if (m == maxsub) {
                    memcpy(bmat, c_out, (size_t)nd * sizeof(double));
                    apply_h_s2(sp, heff, gact, spin_pen, target_s2,
                               bmat, hb, NULL);
                    m = 1;
                }
                if (gram_schmidt_add(nd, m, bmat, res)) {
                    apply_h_s2(sp, heff, gact, spin_pen, target_s2,
                               &bmat[m * nd], &hb[m * nd], NULL);
                    m = m + 1;
                } else {
                    it = 60;
                }
            }
            it = it + 1;
        }
        e_ex = eval_ci_expectation(sp, heff, gact, c_out, s2_out);
        free(bmat);
        free(hb);
        free(hsub);
        free(vsub);
        free(wsub);
        free(res);
    }
    return e_ex;
}

static void add_epq_spin(
    const MvffCISpace *sp, unsigned int mask, int idx_other,
    int is_alpha, double ci, double *epq)
{
    int na;
    int nb;
    int nd;
    int q;
    int p;
    int idx;
    na = sp->n_act;
    nb = sp->nb_str;
    nd = sp->ndet;
    idx = is_alpha ? (sp->a_idx[mask] * nb + idx_other)
                   : (idx_other * nb + sp->b_idx[mask]);
    q = 0;
    while (q < na) {
        if (((mask >> q) & 1u) != 0u) {
            size_t base;
            base = ((size_t)q * (size_t)na + (size_t)q) * (size_t)nd;
            epq[base + (size_t)idx] = epq[base + (size_t)idx] + ci;
            p = 0;
            while (p < na) {
                if (p != q && (((mask >> p) & 1u) == 0u)) {
                    unsigned int m2;
                    int sgn;
                    int jpos;
                    size_t bpq;
                    m2 = (mask ^ (1u << q)) | (1u << p);
                    sgn = parity_between(mask, p, q);
                    jpos = is_alpha
                           ? (sp->a_idx[m2] * nb + idx_other)
                           : (idx_other * nb + sp->b_idx[m2]);
                    bpq = ((size_t)p * (size_t)na + (size_t)q)
                          * (size_t)nd;
                    epq[bpq + (size_t)jpos] =
                        epq[bpq + (size_t)jpos] + (double)sgn * ci;
                }
                p = p + 1;
            }
        }
        q = q + 1;
    }
}

static void fill_rdm1_from_epq(
    int na, int nd, const double *c, const double *epq, double *d1)
{
    int t;
    int u;
    int r;
    t = 0;
    while (t < na) {
        u = 0;
        while (u < na) {
            const double *etu;
            double s;
            etu = &epq[((size_t)t * (size_t)na + (size_t)u)
                       * (size_t)nd];
            s = 0.0;
            r = 0;
            while (r < nd) {
                s = s + c[r] * etu[r];
                r = r + 1;
            }
            d1[t * na + u] = s;
            u = u + 1;
        }
        t = t + 1;
    }
}

static void fill_rdm2_from_epq(
    int na, int nd, const double *epq, const double *d1, double *gam)
{
    int t;
    int u;
    int v;
    int w;
    int r;
    t = 0;
    while (t < na) {
        u = 0;
        while (u < na) {
            const double *eut;
            eut = &epq[((size_t)u * (size_t)na + (size_t)t)
                       * (size_t)nd];
            v = 0;
            while (v < na) {
                w = 0;
                while (w < na) {
                    const double *evw;
                    double s;
                    evw = &epq[((size_t)v * (size_t)na + (size_t)w)
                               * (size_t)nd];
                    s = 0.0;
                    r = 0;
                    while (r < nd) {
                        s = s + eut[r] * evw[r];
                        r = r + 1;
                    }
                    if (u == v) {
                        s = s - d1[t * na + w];
                    }
                    gam[((t * na + u) * na + v) * na + w] = s;
                    w = w + 1;
                }
                v = v + 1;
            }
            u = u + 1;
        }
        t = t + 1;
    }
}

static void compute_rdm12(
    const MvffCISpace *sp, const double *c, double *d1, double *gam)
{
    int na;
    int nd;
    double *epq;
    int ia;
    int ib;
    na = sp->n_act;
    nd = sp->ndet;
    memset(d1, 0, (size_t)na * (size_t)na * sizeof(double));
    memset(gam, 0, (size_t)na * (size_t)na * (size_t)na * (size_t)na
                   * sizeof(double));
    epq = (double *)calloc((size_t)na * (size_t)na * (size_t)nd,
                           sizeof(double));
    ia = 0;
    while (ia < sp->na_str) {
        ib = 0;
        while (ib < sp->nb_str) {
            double ci;
            ci = c[ia * sp->nb_str + ib];
            if (fabs(ci) >= 1e-15) {
                add_epq_spin(sp, sp->a_str[ia], ib, 1, ci, epq);
                add_epq_spin(sp, sp->b_str[ib], ia, 0, ci, epq);
            }
            ib = ib + 1;
        }
        ia = ia + 1;
    }
    fill_rdm1_from_epq(na, nd, c, epq, d1);
    fill_rdm2_from_epq(na, nd, epq, d1, gam);
    free(epq);
}

static void act_eri_step1(
    const MvffMol *mol, const double *c_mat, int nc, int na,
    double *t1)
{
    int n;
    size_t n2;
    int i;
    int j;
    int k;
    int l;
    int w;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            const double *emn;
            size_t ij;
            size_t ji;
            ij = (size_t)i * (size_t)n + (size_t)j;
            ji = (size_t)j * (size_t)n + (size_t)i;
            emn = &mol->eri[ij * n2];
            k = 0;
            while (k < n) {
                w = 0;
                while (w < na) {
                    double s;
                    s = 0.0;
                    l = 0;
                    while (l < n) {
                        s = s + emn[k * n + l] * c_mat[l * n + nc + w];
                        l = l + 1;
                    }
                    t1[(ij * (size_t)n + (size_t)k) * (size_t)na
                       + (size_t)w] = s;
                    t1[(ji * (size_t)n + (size_t)k) * (size_t)na
                       + (size_t)w] = s;
                    w = w + 1;
                }
                k = k + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void act_eri_step2(
    int n, const double *c_mat, int nc, int na,
    const double *t1, double *t2)
{
    int i;
    int j;
    int k;
    int v;
    int w;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            size_t ij;
            size_t ji;
            ij = (size_t)i * (size_t)n + (size_t)j;
            ji = (size_t)j * (size_t)n + (size_t)i;
            v = 0;
            while (v < na) {
                w = v;
                while (w < na) {
                    double s;
                    s = 0.0;
                    k = 0;
                    while (k < n) {
                        size_t ix;
                        ix = (ij * (size_t)n + (size_t)k) * (size_t)na
                             + (size_t)w;
                        s = s + t1[ix] * c_mat[k * n + nc + v];
                        k = k + 1;
                    }
                    t2[(ij * (size_t)na + (size_t)v) * (size_t)na
                       + (size_t)w] = s;
                    t2[(ij * (size_t)na + (size_t)w) * (size_t)na
                       + (size_t)v] = s;
                    t2[(ji * (size_t)na + (size_t)v) * (size_t)na
                       + (size_t)w] = s;
                    t2[(ji * (size_t)na + (size_t)w) * (size_t)na
                       + (size_t)v] = s;
                    w = w + 1;
                }
                v = v + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void act_eri_step3(
    int n, const double *c_mat, int nc, int na,
    const double *t2, double *t3)
{
    int i;
    int j;
    int u;
    int v;
    int w;
    i = 0;
    while (i < n) {
        u = 0;
        while (u < na) {
            v = 0;
            while (v < na) {
                w = v;
                while (w < na) {
                    double s;
                    size_t base;
                    s = 0.0;
                    j = 0;
                    while (j < n) {
                        size_t ix;
                        ix = (((size_t)i * (size_t)n + (size_t)j)
                              * (size_t)na + (size_t)v) * (size_t)na
                             + (size_t)w;
                        s = s + t2[ix] * c_mat[j * n + nc + u];
                        j = j + 1;
                    }
                    base = ((size_t)i * (size_t)na + (size_t)u)
                           * (size_t)na;
                    t3[(base + (size_t)v) * (size_t)na + (size_t)w] = s;
                    t3[(base + (size_t)w) * (size_t)na + (size_t)v] = s;
                    w = w + 1;
                }
                v = v + 1;
            }
            u = u + 1;
        }
        i = i + 1;
    }
}

static void act_eri_step4(
    int n, const double *c_mat, int na, const double *t3, double *puvw)
{
    int i;
    int k;
    int u;
    int v;
    int w;
    k = 0;
    while (k < n) {
        u = 0;
        while (u < na) {
            v = 0;
            while (v < na) {
                w = v;
                while (w < na) {
                    double s;
                    size_t base;
                    s = 0.0;
                    i = 0;
                    while (i < n) {
                        size_t ix;
                        ix = (((size_t)i * (size_t)na + (size_t)u)
                              * (size_t)na + (size_t)v) * (size_t)na
                             + (size_t)w;
                        s = s + c_mat[i * n + k] * t3[ix];
                        i = i + 1;
                    }
                    base = ((size_t)k * (size_t)na + (size_t)u)
                           * (size_t)na;
                    puvw[(base + (size_t)v) * (size_t)na
                         + (size_t)w] = s;
                    puvw[(base + (size_t)w) * (size_t)na
                         + (size_t)v] = s;
                    w = w + 1;
                }
                v = v + 1;
            }
            u = u + 1;
        }
        k = k + 1;
    }
}

static void transform_act_eris(
    const MvffMol *mol, const double *c_mat, int nc, int na,
    double *puvw, double *gact)
{
    int n;
    size_t n2;
    double *t1;
    double *t2;
    double *t3;
    int i;
    int u;
    int v;
    int w;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    t1 = (double *)calloc(n2 * (size_t)n * (size_t)na, sizeof(double));
    act_eri_step1(mol, c_mat, nc, na, t1);
    t2 = (double *)calloc(n2 * (size_t)na * (size_t)na, sizeof(double));
    act_eri_step2(n, c_mat, nc, na, t1, t2);
    free(t1);
    t3 = (double *)calloc((size_t)n * (size_t)na * (size_t)na
                          * (size_t)na, sizeof(double));
    act_eri_step3(n, c_mat, nc, na, t2, t3);
    free(t2);
    act_eri_step4(n, c_mat, na, t3, puvw);
    free(t3);
    i = 0;
    while (i < na) {
        u = 0;
        while (u < na) {
            v = 0;
            while (v < na) {
                w = 0;
                while (w < na) {
                    size_t ix;
                    ix = (((size_t)(nc + i) * (size_t)na + (size_t)u)
                          * (size_t)na + (size_t)v) * (size_t)na
                         + (size_t)w;
                    gact[((i * na + u) * na + v) * na + w] = puvw[ix];
                    w = w + 1;
                }
                v = v + 1;
            }
            u = u + 1;
        }
        i = i + 1;
    }
}

static void mat_mul_sq(
    int n, const double *a, const double *b, double *c)
{
    int i;
    int j;
    int k;
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            k = 0;
            while (k < n) {
                s = s + a[i * n + k] * b[k * n + j];
                k = k + 1;
            }
            c[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
}

static void skew_exp(int n, const double *kmat, double *umat) {
    size_t n2;
    size_t z;
    double mx;
    double scale;
    double fact;
    int nsq;
    int k;
    double *a;
    double *p;
    double *tmp;
    n2 = (size_t)n * (size_t)n;
    mx = 0.0;
    z = 0;
    while (z < n2) {
        if (fabs(kmat[z]) > mx) {
            mx = fabs(kmat[z]);
        }
        z = z + 1;
    }
    nsq = 0;
    scale = 1.0;
    while (mx * scale > 0.15) {
        scale = scale * 0.5;
        nsq = nsq + 1;
    }
    a = (double *)calloc(n2, sizeof(double));
    p = (double *)calloc(n2, sizeof(double));
    tmp = (double *)calloc(n2, sizeof(double));
    z = 0;
    while (z < n2) {
        a[z] = kmat[z] * scale;
        z = z + 1;
    }
    memset(umat, 0, n2 * sizeof(double));
    k = 0;
    while (k < n) {
        umat[k * n + k] = 1.0;
        p[k * n + k] = 1.0;
        k = k + 1;
    }
    fact = 1.0;
    k = 1;
    while (k <= 12) {
        fact = fact * (double)k;
        mat_mul_sq(n, p, a, tmp);
        memcpy(p, tmp, n2 * sizeof(double));
        z = 0;
        while (z < n2) {
            umat[z] = umat[z] + p[z] / fact;
            z = z + 1;
        }
        k = k + 1;
    }
    k = 0;
    while (k < nsq) {
        mat_mul_sq(n, umat, umat, tmp);
        memcpy(umat, tmp, n2 * sizeof(double));
        k = k + 1;
    }
    free(a);
    free(p);
    free(tmp);
}

static void ao_to_mo_sym(
    int n, const double *a_ao, const double *c_mat, double *a_mo)
{
    size_t n2;
    double *tmp;
    int i;
    int j;
    int k;
    n2 = (size_t)n * (size_t)n;
    tmp = (double *)calloc(n2, sizeof(double));
    mat_mul_sq(n, a_ao, c_mat, tmp);
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            k = 0;
            while (k < n) {
                s = s + c_mat[k * n + i] * tmp[k * n + j];
                k = k + 1;
            }
            a_mo[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    free(tmp);
}

static void build_active_fock(
    const MvffMol *mol, const double *c_mat, int nc, int na,
    const double *d1, double *fa_mo)
{
    int n;
    size_t n2;
    double *pa;
    double *fa_ao;
    int i;
    int j;
    int k;
    int l;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    pa = (double *)calloc(n2, sizeof(double));
    fa_ao = (double *)calloc(n2, sizeof(double));
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            k = 0;
            while (k < na) {
                l = 0;
                while (l < na) {
                    s = s + d1[k * na + l] * c_mat[i * n + nc + k]
                            * c_mat[j * n + nc + l];
                    l = l + 1;
                }
                k = k + 1;
            }
            pa[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            double g;
            g = 0.0;
            k = 0;
            while (k < n) {
                l = 0;
                while (l < n) {
                    double pkl;
                    pkl = pa[k * n + l];
                    if (fabs(pkl) >= 1e-14) {
                        size_t ixj;
                        size_t ixk;
                        ixj = ((size_t)i * (size_t)n + (size_t)j) * n2
                              + (size_t)k * (size_t)n + (size_t)l;
                        ixk = ((size_t)i * (size_t)n + (size_t)l) * n2
                              + (size_t)k * (size_t)n + (size_t)j;
                        g = g + pkl * (mol->eri[ixj]
                                       - 0.5 * mol->eri[ixk]);
                    }
                    l = l + 1;
                }
                k = k + 1;
            }
            fa_ao[i * n + j] = g;
            fa_ao[j * n + i] = g;
            j = j + 1;
        }
        i = i + 1;
    }
    ao_to_mo_sym(n, fa_ao, c_mat, fa_mo);
    free(pa);
    free(fa_ao);
}

static double build_core_fock_mo(
    const MvffMol *mol, const double *c_mat, int nc, double *fc_mo)
{
    int n;
    size_t n2;
    double *pc;
    double *fc_ao;
    double ecore;
    int i;
    int j;
    int c;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    pc = (double *)calloc(n2, sizeof(double));
    fc_ao = (double *)calloc(n2, sizeof(double));
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            c = 0;
            while (c < nc) {
                s = s + 2.0 * c_mat[i * n + c] * c_mat[j * n + c];
                c = c + 1;
            }
            pc[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    mvff_build_fock(mol, pc, fc_ao);
    ecore = mvff_nuc_rep(mol);
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            ecore = ecore + 0.5 * pc[i * n + j]
                    * (mol->h_mat[i * n + j] + fc_ao[i * n + j]);
            j = j + 1;
        }
        i = i + 1;
    }
    ao_to_mo_sym(n, fc_ao, c_mat, fc_mo);
    free(pc);
    free(fc_ao);
    return ecore;
}

static void eval_cas_state(
    const MvffMol *mol, const MvffCISpace *sp, int nc,
    const double *c_mat, double spin_pen, double target_s2,
    double *e_out, double *c_ci, double *s2_out,
    double *d1, double *gam, double *fc_mo, double *fa_mo,
    double *puvw)
{
    int n;
    int na;
    size_t n2;
    double ecore;
    double eact;
    n = mol->nbf;
    na = sp->n_act;
    n2 = (size_t)n * (size_t)n;
    ecore = build_core_fock_mo(mol, c_mat, nc, fc_mo);
    eact = 0.0;
    if (na > 0) {
        double heff[MVFF_MAX_ACT * MVFF_MAX_ACT];
        double gact[MVFF_MAX_ACT * MVFF_MAX_ACT
                    * MVFF_MAX_ACT * MVFF_MAX_ACT];
        int i;
        int j;
        i = 0;
        while (i < na) {
            j = 0;
            while (j < na) {
                heff[i * na + j] = fc_mo[(nc + i) * n + (nc + j)];
                j = j + 1;
            }
            i = i + 1;
        }
        transform_act_eris(mol, c_mat, nc, na, puvw, gact);
        eact = solve_ci_davidson(sp, heff, gact, spin_pen, target_s2,
                                 c_ci, s2_out);
        compute_rdm12(sp, c_ci, d1, gam);
        if (fa_mo != NULL) {
            build_active_fock(mol, c_mat, nc, na, d1, fa_mo);
        }
    } else {
        if (s2_out != NULL) {
            *s2_out = 0.0;
        }
        if (fa_mo != NULL) {
            memset(fa_mo, 0, n2 * sizeof(double));
        }
    }
    *e_out = ecore + eact;
}

static void build_gen_fock(
    int n, int nc, int na, const double *fc_mo, const double *fa_mo,
    const double *d1, const double *gam, const double *puvw,
    double *fgen)
{
    int p;
    int q;
    int t;
    int u;
    int v;
    int w;
    memset(fgen, 0, (size_t)n * (size_t)n * sizeof(double));
    p = 0;
    while (p < nc) {
        q = 0;
        while (q < n) {
            double ft;
            ft = fc_mo[p * n + q] + fa_mo[p * n + q];
            fgen[p * n + q] = 2.0 * ft;
            q = q + 1;
        }
        p = p + 1;
    }
    t = 0;
    while (t < na) {
        p = nc + t;
        q = 0;
        while (q < n) {
            double s;
            s = 0.0;
            u = 0;
            while (u < na) {
                s = s + d1[t * na + u] * fc_mo[(nc + u) * n + q];
                u = u + 1;
            }
            u = 0;
            while (u < na) {
                v = 0;
                while (v < na) {
                    w = 0;
                    while (w < na) {
                        size_t ix;
                        ix = (((size_t)q * (size_t)na + (size_t)u)
                              * (size_t)na + (size_t)v) * (size_t)na
                             + (size_t)w;
                        s = s + gam[((t * na + u) * na + v) * na + w]
                                * puvw[ix];
                        w = w + 1;
                    }
                    v = v + 1;
                }
                u = u + 1;
            }
            fgen[p * n + q] = s;
            q = q + 1;
        }
        t = t + 1;
    }
}

static double eval_orb_grad(
    int n, int nc, int na, const double *fgen, const double *fc_mo,
    const double *fa_mo, const double *d1, const double *gprev,
    double *gcur, double *zcur, double *gdot_out, double *gdot_pr_out)
{
    double gnorm;
    double gdot;
    double gdot_pr;
    int p;
    int q;
    gnorm = 0.0;
    gdot = 0.0;
    gdot_pr = 0.0;
    p = 0;
    while (p < nc + na) {
        int q0;
        q0 = (p < nc) ? nc : (nc + na);
        q = q0;
        while (q < n) {
            double gpq;
            double np_o;
            double nq_o;
            double hd;
            double zpq;
            gpq = 2.0 * (fgen[p * n + q] - fgen[q * n + p]);
            gnorm = gnorm + gpq * gpq;
            np_o = (p < nc) ? 2.0 : d1[(p - nc) * na + (p - nc)];
            nq_o = (q < nc + na) ? d1[(q - nc) * na + (q - nc)] : 0.0;
            hd = fabs(2.0 * (np_o - nq_o)
                      * ((fc_mo[q * n + q] + fa_mo[q * n + q])
                         - (fc_mo[p * n + p] + fa_mo[p * n + p])));
            if (hd < 0.25) {
                hd = 0.25;
            }
            zpq = gpq / hd;
            gcur[p * n + q] = gpq;
            zcur[p * n + q] = zpq;
            gdot = gdot + gpq * zpq;
            gdot_pr = gdot_pr + (gpq - gprev[p * n + q]) * zpq;
            q = q + 1;
        }
        p = p + 1;
    }
    *gdot_out = gdot;
    *gdot_pr_out = gdot_pr;
    return sqrt(gnorm);
}

static void apply_cg_dir(
    int n, int nc, int na, double beta, const double *zcur,
    double *pdir, double *krot)
{
    double max_k;
    double cap;
    int p;
    int q;
    max_k = 0.0;
    memset(krot, 0, (size_t)n * (size_t)n * sizeof(double));
    p = 0;
    while (p < nc + na) {
        int q0;
        q0 = (p < nc) ? nc : (nc + na);
        q = q0;
        while (q < n) {
            double dv;
            dv = -zcur[p * n + q] + beta * pdir[p * n + q];
            pdir[p * n + q] = dv;
            if (fabs(dv) > max_k) {
                max_k = fabs(dv);
            }
            q = q + 1;
        }
        p = p + 1;
    }
    cap = (max_k > 0.45) ? (0.45 / max_k) : 1.0;
    p = 0;
    while (p < nc + na) {
        int q0;
        q0 = (p < nc) ? nc : (nc + na);
        q = q0;
        while (q < n) {
            krot[p * n + q] = cap * pdir[p * n + q];
            krot[q * n + p] = -krot[p * n + q];
            q = q + 1;
        }
        p = p + 1;
    }
}

static double build_cg_step(
    int n, int nc, int na, int it,
    const double *fgen, const double *fc_mo, const double *fa_mo,
    const double *d1, double *gprev, double *pdir,
    double *gdot_prev, double *krot)
{
    size_t n2;
    double *gcur;
    double *zcur;
    double gnorm;
    double gdot;
    double gdot_pr;
    double beta;
    n2 = (size_t)n * (size_t)n;
    gcur = (double *)calloc(n2, sizeof(double));
    zcur = (double *)calloc(n2, sizeof(double));
    gnorm = eval_orb_grad(n, nc, na, fgen, fc_mo, fa_mo, d1, gprev,
                          gcur, zcur, &gdot, &gdot_pr);
    beta = 0.0;
    if (it > 0 && *gdot_prev > 1e-18 && (it % 10 != 0)) {
        beta = gdot_pr / (*gdot_prev);
        if (beta < 0.0 || beta > 2.0) {
            beta = 0.0;
        }
    }
    apply_cg_dir(n, nc, na, beta, zcur, pdir, krot);
    memcpy(gprev, gcur, n2 * sizeof(double));
    *gdot_prev = gdot;
    free(gcur);
    free(zcur);
    return gnorm;
}

static void canon_fock_block(
    int n, int off, int m, const double *fc_mo, const double *fa_mo,
    double *ublk)
{
    if (m > 1) {
        double *b;
        double *w;
        double *v;
        int i;
        int j;
        b = (double *)calloc((size_t)m * (size_t)m, sizeof(double));
        w = (double *)calloc((size_t)m, sizeof(double));
        v = (double *)calloc((size_t)m * (size_t)m, sizeof(double));
        i = 0;
        while (i < m) {
            j = 0;
            while (j < m) {
                int pi;
                int pj;
                pi = off + i;
                pj = off + j;
                b[i * m + j] = fc_mo[pi * n + pj] + fa_mo[pi * n + pj];
                j = j + 1;
            }
            i = i + 1;
        }
        mvff_jacobi(m, b, w, v);
        i = 0;
        while (i < m) {
            j = 0;
            while (j < m) {
                ublk[(off + i) * n + (off + j)] = v[i * m + j];
                j = j + 1;
            }
            i = i + 1;
        }
        free(b);
        free(w);
        free(v);
    }
}

static void canon_nat_block(
    int n, int nc, int na, const double *d1, double *ublk)
{
    if (na > 1) {
        double *b;
        double *w;
        double *v;
        int i;
        int j;
        b = (double *)calloc((size_t)na * (size_t)na, sizeof(double));
        w = (double *)calloc((size_t)na, sizeof(double));
        v = (double *)calloc((size_t)na * (size_t)na, sizeof(double));
        i = 0;
        while (i < na) {
            j = 0;
            while (j < na) {
                b[i * na + j] = -d1[i * na + j];
                j = j + 1;
            }
            i = i + 1;
        }
        mvff_jacobi(na, b, w, v);
        i = 0;
        while (i < na) {
            j = 0;
            while (j < na) {
                ublk[(nc + i) * n + (nc + j)] = v[i * na + j];
                j = j + 1;
            }
            i = i + 1;
        }
        free(b);
        free(w);
        free(v);
    }
}

static void canonicalize_blocks(
    int n, int nc, int na, const double *fc_mo, const double *fa_mo,
    const double *d1, double *c_mat)
{
    size_t n2;
    double *ublk;
    double *ctry;
    int nv;
    int i;
    n2 = (size_t)n * (size_t)n;
    nv = n - nc - na;
    ublk = (double *)calloc(n2, sizeof(double));
    ctry = (double *)calloc(n2, sizeof(double));
    i = 0;
    while (i < n) {
        ublk[i * n + i] = 1.0;
        i = i + 1;
    }
    canon_fock_block(n, 0, nc, fc_mo, fa_mo, ublk);
    canon_nat_block(n, nc, na, d1, ublk);
    canon_fock_block(n, nc + na, nv, fc_mo, fa_mo, ublk);
    mat_mul_sq(n, c_mat, ublk, ctry);
    memcpy(c_mat, ctry, n2 * sizeof(double));
    free(ublk);
    free(ctry);
}

static void dyn_eri_step1(
    const MvffMol *mol, const double *c_mat, int n_frozen, int n_occ_c,
    double *t1)
{
    int n;
    size_t n2;
    int i;
    int j;
    int k;
    int l;
    int o;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            const double *emn;
            size_t ij;
            size_t ji;
            ij = (size_t)i * (size_t)n + (size_t)j;
            ji = (size_t)j * (size_t)n + (size_t)i;
            emn = &mol->eri[ij * n2];
            k = 0;
            while (k < n) {
                o = 0;
                while (o < n_occ_c) {
                    double s;
                    int mo;
                    mo = n_frozen + o;
                    s = 0.0;
                    l = 0;
                    while (l < n) {
                        s = s + emn[k * n + l] * c_mat[l * n + mo];
                        l = l + 1;
                    }
                    t1[(ij * (size_t)n + (size_t)k) * (size_t)n_occ_c
                       + (size_t)o] = s;
                    t1[(ji * (size_t)n + (size_t)k) * (size_t)n_occ_c
                       + (size_t)o] = s;
                    o = o + 1;
                }
                k = k + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void dyn_eri_step2(
    int n, const double *c_mat, int nc, int n_occ_c, int n_ext,
    const double *t1, double *t2)
{
    int i;
    int j;
    int k;
    int a;
    int o;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            size_t ij;
            size_t ji;
            ij = (size_t)i * (size_t)n + (size_t)j;
            ji = (size_t)j * (size_t)n + (size_t)i;
            a = 0;
            while (a < n_ext) {
                int ma;
                ma = nc + a;
                o = 0;
                while (o < n_occ_c) {
                    double s;
                    s = 0.0;
                    k = 0;
                    while (k < n) {
                        size_t ix;
                        ix = (ij * (size_t)n + (size_t)k)
                             * (size_t)n_occ_c + (size_t)o;
                        s = s + t1[ix] * c_mat[k * n + ma];
                        k = k + 1;
                    }
                    t2[(ij * (size_t)n_ext + (size_t)a)
                       * (size_t)n_occ_c + (size_t)o] = s;
                    t2[(ji * (size_t)n_ext + (size_t)a)
                       * (size_t)n_occ_c + (size_t)o] = s;
                    o = o + 1;
                }
                a = a + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
}

static void dyn_eri_step3(
    int n, const double *c_mat, int n_frozen, int n_occ_c, int n_ext,
    const double *t2, double *t3)
{
    int i;
    int j;
    int o;
    int a2;
    int o2;
    i = 0;
    while (i < n) {
        o = 0;
        while (o < n_occ_c) {
            int mo1;
            mo1 = n_frozen + o;
            a2 = 0;
            while (a2 < n_ext) {
                o2 = 0;
                while (o2 < n_occ_c) {
                    double s;
                    size_t dst;
                    s = 0.0;
                    j = 0;
                    while (j < n) {
                        size_t ix;
                        ix = (((size_t)i * (size_t)n + (size_t)j)
                              * (size_t)n_ext + (size_t)a2)
                             * (size_t)n_occ_c + (size_t)o2;
                        s = s + t2[ix] * c_mat[j * n + mo1];
                        j = j + 1;
                    }
                    dst = (((size_t)i * (size_t)n_occ_c + (size_t)o)
                           * (size_t)n_ext + (size_t)a2)
                          * (size_t)n_occ_c + (size_t)o2;
                    t3[dst] = s;
                    o2 = o2 + 1;
                }
                a2 = a2 + 1;
            }
            o = o + 1;
        }
        i = i + 1;
    }
}

static void dyn_eri_step4(
    int n, const double *c_mat, int nc, int n_occ_c, int n_ext,
    const double *t3, double *moint)
{
    int i;
    int a;
    int o;
    int a2;
    int o2;
    a = 0;
    while (a < n_ext) {
        int ma1;
        ma1 = nc + a;
        o = 0;
        while (o < n_occ_c) {
            a2 = 0;
            while (a2 < n_ext) {
                o2 = 0;
                while (o2 < n_occ_c) {
                    double s;
                    size_t dst;
                    s = 0.0;
                    i = 0;
                    while (i < n) {
                        size_t ix;
                        ix = (((size_t)i * (size_t)n_occ_c + (size_t)o)
                              * (size_t)n_ext + (size_t)a2)
                             * (size_t)n_occ_c + (size_t)o2;
                        s = s + c_mat[i * n + ma1] * t3[ix];
                        i = i + 1;
                    }
                    dst = (((size_t)a * (size_t)n_occ_c + (size_t)o)
                           * (size_t)n_ext + (size_t)a2)
                          * (size_t)n_occ_c + (size_t)o2;
                    moint[dst] = s;
                    o2 = o2 + 1;
                }
                a2 = a2 + 1;
            }
            o = o + 1;
        }
        a = a + 1;
    }
}

static double *transform_dyn_eris(
    const MvffMol *mol, const double *c_mat,
    int n_frozen, int nc, int na)
{
    int n;
    int n_occ_c;
    int n_ext;
    size_t n2;
    double *t1;
    double *t2;
    double *t3;
    double *moint;
    n = mol->nbf;
    n_occ_c = nc + na - n_frozen;
    n_ext = n - nc;
    n2 = (size_t)n * (size_t)n;
    t1 = (double *)calloc(n2 * (size_t)n * (size_t)n_occ_c,
                          sizeof(double));
    dyn_eri_step1(mol, c_mat, n_frozen, n_occ_c, t1);
    t2 = (double *)calloc(n2 * (size_t)n_ext * (size_t)n_occ_c,
                          sizeof(double));
    dyn_eri_step2(n, c_mat, nc, n_occ_c, n_ext, t1, t2);
    free(t1);
    t3 = (double *)calloc((size_t)n * (size_t)n_occ_c
                          * (size_t)n_ext * (size_t)n_occ_c,
                          sizeof(double));
    dyn_eri_step3(n, c_mat, n_frozen, n_occ_c, n_ext, t2, t3);
    free(t2);
    moint = (double *)calloc((size_t)n_ext * (size_t)n_occ_c
                             * (size_t)n_ext * (size_t)n_occ_c,
                             sizeof(double));
    dyn_eri_step4(n, c_mat, nc, n_occ_c, n_ext, t3, moint);
    free(t3);
    return moint;
}

static double moi_get(
    const double *moint, int n_occ_c, int n_ext,
    int o1, int a1, int o2, int a2)
{
    size_t idx;
    idx = (((size_t)a1 * (size_t)n_occ_c + (size_t)o1)
           * (size_t)n_ext + (size_t)a2)
          * (size_t)n_occ_c + (size_t)o2;
    return moint[idx];
}

static double dyn_ccvv(
    const double *moint, const double *eps,
    int n_frozen, int nc, int na, int n_ext)
{
    int n_in;
    int n_occ_c;
    double e_sum;
    int i;
    int j;
    int a;
    int b;
    n_in = nc - n_frozen;
    n_occ_c = n_in + na;
    e_sum = 0.0;
    i = 0;
    while (i < n_in) {
        j = 0;
        while (j < n_in) {
            a = na;
            while (a < n_ext) {
                b = na;
                while (b < n_ext) {
                    double g1;
                    double g2;
                    double den;
                    g1 = moi_get(moint, n_occ_c, n_ext, i, a, j, b);
                    g2 = moi_get(moint, n_occ_c, n_ext, i, b, j, a);
                    den = eps[nc + a] + eps[nc + b]
                          - eps[n_frozen + i] - eps[n_frozen + j];
                    if (den > 0.05) {
                        e_sum = e_sum - g1 * (2.0 * g1 - g2) / den;
                    }
                    b = b + 1;
                }
                a = a + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return e_sum;
}

static double dyn_cavv(
    const double *moint, const double *eps, const double *d1,
    int n_frozen, int nc, int na, int n_ext)
{
    int n_in;
    int n_occ_c;
    double e_sum;
    int i;
    int t;
    int a;
    int b;
    n_in = nc - n_frozen;
    n_occ_c = n_in + na;
    e_sum = 0.0;
    i = 0;
    while (i < n_in) {
        t = 0;
        while (t < na) {
            double nt;
            nt = d1[t * na + t];
            if (nt >= 1e-10) {
                a = na;
                while (a < n_ext) {
                    b = na;
                    while (b < n_ext) {
                        double g1;
                        double g2;
                        double den;
                        g1 = moi_get(moint, n_occ_c, n_ext,
                                     i, a, n_in + t, b);
                        g2 = moi_get(moint, n_occ_c, n_ext,
                                     i, b, n_in + t, a);
                        den = eps[nc + a] + eps[nc + b]
                              - eps[n_frozen + i] - eps[nc + t];
                        if (den > 0.05) {
                            e_sum = e_sum
                                    - nt * g1 * (2.0 * g1 - g2) / den;
                        }
                        b = b + 1;
                    }
                    a = a + 1;
                }
            }
            t = t + 1;
        }
        i = i + 1;
    }
    return e_sum;
}

static double dyn_ccvv_cavv(
    const double *moint, const double *eps, const double *d1,
    int n_frozen, int nc, int na, int n_ext)
{
    double e1;
    double e2;
    e1 = dyn_ccvv(moint, eps, n_frozen, nc, na, n_ext);
    e2 = dyn_cavv(moint, eps, d1, n_frozen, nc, na, n_ext);
    return e1 + e2;
}

static double dyn_aavv(
    const double *moint, const double *eps, const double *gam,
    int n_frozen, int nc, int na, int n_ext)
{
    int n_in;
    int n_occ_c;
    double e_sum;
    int a;
    int b;
    int t;
    int u;
    int v;
    int w;
    n_in = nc - n_frozen;
    n_occ_c = n_in + na;
    e_sum = 0.0;
    a = na;
    while (a < n_ext) {
        b = na;
        while (b < n_ext) {
            t = 0;
            while (t < na) {
                u = 0;
                while (u < na) {
                    double taub;
                    taub = moi_get(moint, n_occ_c, n_ext,
                                   n_in + t, a, n_in + u, b);
                    v = 0;
                    while (v < na) {
                        w = 0;
                        while (w < na) {
                            double gp;
                            gp = gam[((t * na + v) * na + u) * na + w];
                            if (fabs(gp) >= 1e-12) {
                                double vawb;
                                double den;
                                vawb = moi_get(moint, n_occ_c, n_ext,
                                               n_in + v, a,
                                               n_in + w, b);
                                den = eps[nc + a] + eps[nc + b]
                                      - 0.5 * (eps[nc + t] + eps[nc + u]
                                               + eps[nc + v]
                                               + eps[nc + w]);
                                if (den > 0.05) {
                                    e_sum = e_sum
                                        - 0.5 * gp * taub * vawb / den;
                                }
                            }
                            w = w + 1;
                        }
                        v = v + 1;
                    }
                    u = u + 1;
                }
                t = t + 1;
            }
            b = b + 1;
        }
        a = a + 1;
    }
    return e_sum;
}

static double dyn_semi5_pair(
    const double *cmat, const double *kmat, const double *eps,
    const double *d1, const double *gam, int nc, int na,
    double sing_amp, double den_base)
{
    double n_tot;
    double w_den;
    double contrib;
    int t;
    int u;
    int v;
    int w;
    n_tot = -2.0 * sing_amp * sing_amp;
    w_den = 0.0;
    t = 0;
    while (t < na) {
        u = 0;
        while (u < na) {
            double ctu;
            double ktu;
            ctu = cmat[t * na + u];
            ktu = kmat[t * na + u];
            v = 0;
            while (v < na) {
                w = 0;
                while (w < na) {
                    double cvw;
                    double kvw;
                    double g1;
                    double g2;
                    double term;
                    cvw = cmat[v * na + w];
                    kvw = kmat[v * na + w];
                    g1 = gam[((t * na + u) * na + w) * na + v]
                         + ((u == w) ? d1[t * na + v] : 0.0);
                    g2 = ((u == w) ? (2.0 * d1[t * na + v]) : 0.0)
                         - gam[((t * na + v) * na + w) * na + u];
                    term = 2.0 * ctu * cvw * g1 - 2.0 * ctu * kvw * g1
                           + ktu * kvw * g2;
                    n_tot = n_tot + term;
                    w_den = w_den + term * 0.5
                            * (eps[nc + u] + eps[nc + w]
                               - eps[nc + t] - eps[nc + v]);
                    w = w + 1;
                }
                v = v + 1;
            }
            u = u + 1;
        }
        t = t + 1;
    }
    contrib = 0.0;
    if (n_tot > 1e-12) {
        double den;
        den = den_base + (w_den / n_tot);
        if (den < 0.25) {
            den = 0.25;
        }
        contrib = -0.5 * n_tot / den;
    }
    return contrib;
}

static double dyn_semi4(
    const double *moint, const double *eps, const double *d1,
    int n_frozen, int nc, int na, int n_ext)
{
    int n_in;
    int n_occ_c;
    double e_sum;
    int i;
    int j;
    int t;
    int a;
    n_in = nc - n_frozen;
    n_occ_c = n_in + na;
    e_sum = 0.0;
    i = 0;
    while (i < n_in) {
        j = 0;
        while (j < n_in) {
            t = 0;
            while (t < na) {
                double hole;
                hole = 2.0 - d1[t * na + t];
                if (hole >= 1e-10) {
                    a = na;
                    while (a < n_ext) {
                        double g1;
                        double g2;
                        double den;
                        g1 = moi_get(moint, n_occ_c, n_ext, i, t, j, a);
                        g2 = moi_get(moint, n_occ_c, n_ext, i, a, j, t);
                        den = eps[nc + t] + eps[nc + a]
                              - eps[n_frozen + i] - eps[n_frozen + j];
                        if (den > 0.15) {
                            e_sum = e_sum
                                    - hole * g1 * (2.0 * g1 - g2) / den;
                        }
                        a = a + 1;
                    }
                }
                t = t + 1;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return e_sum;
}

static double dyn_semi5(
    const double *moint, const double *eps, const double *d1,
    const double *gam, int n_frozen, int nc, int na, int n_ext)
{
    int n_in;
    int n_occ_c;
    double e_sum;
    int i;
    int t;
    int u;
    int a;
    n_in = nc - n_frozen;
    n_occ_c = n_in + na;
    e_sum = 0.0;
    i = 0;
    while (i < n_in) {
        a = na;
        while (a < n_ext) {
            double cmat[MVFF_MAX_ACT * MVFF_MAX_ACT];
            double kmat[MVFF_MAX_ACT * MVFF_MAX_ACT];
            double sing_amp;
            sing_amp = 0.0;
            t = 0;
            while (t < na) {
                u = 0;
                while (u < na) {
                    double ctu;
                    double ktu;
                    ctu = moi_get(moint, n_occ_c, n_ext,
                                  i, a, n_in + t, u);
                    ktu = moi_get(moint, n_occ_c, n_ext,
                                  i, u, n_in + t, a);
                    cmat[t * na + u] = ctu;
                    kmat[t * na + u] = ktu;
                    sing_amp = sing_amp
                               + (ctu - 0.5 * ktu) * d1[t * na + u];
                    u = u + 1;
                }
                t = t + 1;
            }
            e_sum = e_sum + dyn_semi5_pair(
                cmat, kmat, eps, d1, gam, nc, na,
                sing_amp, eps[nc + a] - eps[n_frozen + i]);
            a = a + 1;
        }
        i = i + 1;
    }
    return e_sum;
}

static double dyn_semi(
    const double *moint, const double *eps, const double *d1,
    const double *gam, int n_frozen, int nc, int na, int n_ext)
{
    double e4;
    double e5;
    e4 = dyn_semi4(moint, eps, d1, n_frozen, nc, na, n_ext);
    e5 = dyn_semi5(moint, eps, d1, gam, n_frozen, nc, na, n_ext);
    return e4 + e5;
}

static void compute_dipole(
    const MvffMol *mol, int nc, int na, const double *c_mat,
    const double *d1, double dip[3])
{
    int n;
    size_t n2;
    double *ptot;
    int a;
    int i;
    int j;
    int t;
    int u;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    dip[0] = 0.0;
    dip[1] = 0.0;
    dip[2] = 0.0;
    a = 0;
    while (a < mol->natoms) {
        dip[0] = dip[0] + (double)mol->atoms[a].z_nuc * mol->atoms[a].x;
        dip[1] = dip[1] + (double)mol->atoms[a].z_nuc * mol->atoms[a].y;
        dip[2] = dip[2] + (double)mol->atoms[a].z_nuc * mol->atoms[a].z;
        a = a + 1;
    }
    ptot = (double *)calloc(n2, sizeof(double));
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            a = 0;
            while (a < nc) {
                s = s + 2.0 * c_mat[i * n + a] * c_mat[j * n + a];
                a = a + 1;
            }
            t = 0;
            while (t < na) {
                u = 0;
                while (u < na) {
                    s = s + d1[t * na + u] * c_mat[i * n + nc + t]
                            * c_mat[j * n + nc + u];
                    u = u + 1;
                }
                t = t + 1;
            }
            ptot[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            dip[0] = dip[0] - ptot[i * n + j] * mol->dx_mat[i * n + j];
            dip[1] = dip[1] - ptot[i * n + j] * mol->dy_mat[i * n + j];
            dip[2] = dip[2] - ptot[i * n + j] * mol->dz_mat[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }
    free(ptot);
}

static int line_search_cas(
    const MvffMol *mol, const MvffCISpace *sp, int nc,
    double spin_pen, double target_s2, const double *krot,
    double *c_mat, double *c_ci, double *e_cur, double *s2_cur,
    double *d1, double *gam, double *fc_mo, double *fa_mo, double *puvw)
{
    int n;
    size_t n2;
    double *ka;
    double *umat;
    double *ctry;
    double *citry;
    double alpha;
    int ls;
    int acc;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    ka = (double *)calloc(n2, sizeof(double));
    umat = (double *)calloc(n2, sizeof(double));
    ctry = (double *)calloc(n2, sizeof(double));
    citry = (double *)malloc((size_t)sp->ndet * sizeof(double));
    alpha = 1.0;
    acc = 0;
    ls = 0;
    while (ls < 8 && !acc) {
        size_t z;
        double etry;
        double s2try;
        z = 0;
        while (z < n2) {
            ka[z] = alpha * krot[z];
            z = z + 1;
        }
        skew_exp(n, ka, umat);
        mat_mul_sq(n, c_mat, umat, ctry);
        memcpy(citry, c_ci, (size_t)sp->ndet * sizeof(double));
        eval_cas_state(mol, sp, nc, ctry, spin_pen, target_s2,
                       &etry, citry, &s2try, d1, gam,
                       fc_mo, fa_mo, puvw);
        if (etry < (*e_cur) - 1e-10) {
            memcpy(c_mat, ctry, n2 * sizeof(double));
            memcpy(c_ci, citry, (size_t)sp->ndet * sizeof(double));
            *e_cur = etry;
            *s2_cur = s2try;
            acc = 1;
        } else {
            alpha = alpha * 0.4;
        }
        ls = ls + 1;
    }
    free(ka);
    free(umat);
    free(ctry);
    free(citry);
    return acc;
}

void mvff_run_cluster(
    const MvffMol *mol, int n_frozen, int n_closed, int n_act,
    int n_a, int n_b, double spin_pen, double target_s2,
    const double *c_init, MvffResult *res, double *c_opt_out)
{
    int n;
    int nc;
    int na;
    size_t n2;
    MvffCISpace sp;
    double *c_mat;
    double *c_ci;
    double d1[MVFF_MAX_ACT * MVFF_MAX_ACT];
    double gam[MVFF_MAX_ACT * MVFF_MAX_ACT
               * MVFF_MAX_ACT * MVFF_MAX_ACT];
    double *fc_mo;
    double *fa_mo;
    double *puvw;
    double *fgen;
    double *krot;
    double *gprev;
    double *pdir;
    double *moint;
    double eps[MVFF_MAX_BF];
    double e_cas;
    double s2_val;
    double gdot_prev;
    int it;
    int max_it;
    int p;
    n = mol->nbf;
    nc = n_closed;
    na = n_act;
    n2 = (size_t)n * (size_t)n;
    init_ci_space(&sp, na, n_a, n_b);
    c_mat = (double *)malloc(n2 * sizeof(double));
    memcpy(c_mat, c_init, n2 * sizeof(double));
    c_ci = (double *)calloc((size_t)((sp.ndet > 0) ? sp.ndet : 1),
                            sizeof(double));
    memset(d1, 0, sizeof(d1));
    memset(gam, 0, sizeof(gam));
    fc_mo = (double *)calloc(n2, sizeof(double));
    fa_mo = (double *)calloc(n2, sizeof(double));
    puvw = (double *)calloc((size_t)n * (size_t)((na > 0)
                            ? (na * na * na) : 1), sizeof(double));
    fgen = (double *)calloc(n2, sizeof(double));
    krot = (double *)calloc(n2, sizeof(double));
    gprev = (double *)calloc(n2, sizeof(double));
    pdir = (double *)calloc(n2, sizeof(double));
    e_cas = 0.0;
    s2_val = 0.0;
    eval_cas_state(mol, &sp, nc, c_mat, spin_pen, target_s2,
                   &e_cas, c_ci, &s2_val, d1, gam, fc_mo, fa_mo, puvw);
    gdot_prev = 0.0;
    max_it = (na > 0) ? 60 : 0;
    it = 0;
    while (it < max_it) {
        double gnorm;
        int acc;
        build_gen_fock(n, nc, na, fc_mo, fa_mo, d1, gam, puvw, fgen);
        gnorm = build_cg_step(n, nc, na, it, fgen, fc_mo, fa_mo, d1,
                              gprev, pdir, &gdot_prev, krot);
        if (gnorm < 1e-5) {
            it = max_it;
        } else {
            acc = line_search_cas(
                mol, &sp, nc, spin_pen, target_s2, krot, c_mat, c_ci,
                &e_cas, &s2_val, d1, gam, fc_mo, fa_mo, puvw);
            if (!acc) {
                memset(pdir, 0, n2 * sizeof(double));
                eval_cas_state(mol, &sp, nc, c_mat, spin_pen, target_s2,
                               &e_cas, c_ci, &s2_val, d1, gam,
                               fc_mo, fa_mo, puvw);
                it = max_it;
            }
        }
        it = it + 1;
    }
    canonicalize_blocks(n, nc, na, fc_mo, fa_mo, d1, c_mat);
    if (na > 0) {
        memset(c_ci, 0, (size_t)sp.ndet * sizeof(double));
    }
    eval_cas_state(mol, &sp, nc, c_mat, spin_pen, target_s2,
                   &e_cas, c_ci, &s2_val, d1, gam, fc_mo, fa_mo, puvw);
    compute_dipole(mol, nc, na, c_mat, d1, res->dip);
    res->dip_mag = sqrt(res->dip[0] * res->dip[0]
                        + res->dip[1] * res->dip[1]
                        + res->dip[2] * res->dip[2])
                   * MVFF_DEBYE_PER_AU;
    p = 0;
    while (p < n) {
        eps[p] = fc_mo[p * n + p] + fa_mo[p * n + p];
        p = p + 1;
    }
    moint = transform_dyn_eris(mol, c_mat, n_frozen, nc, na);
    res->e_cas = e_cas;
    res->e_dyn = dyn_ccvv_cavv(moint, eps, d1, n_frozen, nc, na, n - nc)
               + dyn_aavv(moint, eps, gam, n_frozen, nc, na, n - nc)
               + dyn_semi(moint, eps, d1, gam, n_frozen, nc, na,
                          n - nc);
    res->e_tot = e_cas + res->e_dyn;
    res->s2_val = s2_val;
    if (c_opt_out != NULL) {
        memcpy(c_opt_out, c_mat, n2 * sizeof(double));
    }
    free(moint);
    free(c_mat);
    free(c_ci);
    free(fc_mo);
    free(fa_mo);
    free(puvw);
    free(fgen);
    free(krot);
    free(gprev);
    free(pdir);
}

typedef struct {
    double coef;
    int la[3];
    int lb[3];
} DerivTerm;

static int build_dz_terms(
    double a, const int la[3], double b, const int lb[3],
    DerivTerm out[4])
{
    int nt;
    nt = 0;
    if (la[2] > 0) {
        out[nt].coef = (double)la[2];
        memcpy(out[nt].la, la, 3 * sizeof(int));
        memcpy(out[nt].lb, lb, 3 * sizeof(int));
        out[nt].la[2] = out[nt].la[2] - 1;
        nt = nt + 1;
    }
    out[nt].coef = -2.0 * a;
    memcpy(out[nt].la, la, 3 * sizeof(int));
    memcpy(out[nt].lb, lb, 3 * sizeof(int));
    out[nt].la[2] = out[nt].la[2] + 1;
    nt = nt + 1;
    if (lb[2] > 0) {
        out[nt].coef = (double)lb[2];
        memcpy(out[nt].la, la, 3 * sizeof(int));
        memcpy(out[nt].lb, lb, 3 * sizeof(int));
        out[nt].lb[2] = out[nt].lb[2] - 1;
        nt = nt + 1;
    }
    out[nt].coef = -2.0 * b;
    memcpy(out[nt].la, la, 3 * sizeof(int));
    memcpy(out[nt].lb, lb, 3 * sizeof(int));
    out[nt].lb[2] = out[nt].lb[2] + 1;
    nt = nt + 1;
    return nt;
}

static double deriv_z_eri_cbf(
    const MvffBasis *ba, const MvffBasis *bb,
    const MvffBasis *bc, const MvffBasis *bd)
{
    double sum;
    int p;
    int q;
    int r;
    int s;
    sum = 0.0;
    p = 0;
    while (p < ba->nprim) {
        q = 0;
        while (q < bb->nprim) {
            DerivTerm t1[4];
            int n1;
            double cab;
            n1 = build_dz_terms(ba->expn[p], ba->ang,
                                bb->expn[q], bb->ang, t1);
            cab = ba->coef[p] * bb->coef[q];
            r = 0;
            while (r < bc->nprim) {
                s = 0;
                while (s < bd->nprim) {
                    DerivTerm t2[4];
                    int n2;
                    int i;
                    int j;
                    double cc;
                    n2 = build_dz_terms(bc->expn[r], bc->ang,
                                        bd->expn[s], bd->ang, t2);
                    cc = cab * bc->coef[r] * bd->coef[s];
                    i = 0;
                    while (i < n1) {
                        j = 0;
                        while (j < n2) {
                            sum = sum + cc * t1[i].coef * t2[j].coef
                                * mvff_eri_prim(
                                    ba->expn[p], ba->ctr, t1[i].la,
                                    bb->expn[q], bb->ctr, t1[i].lb,
                                    bc->expn[r], bc->ctr, t2[j].la,
                                    bd->expn[s], bd->ctr, t2[j].lb);
                            j = j + 1;
                        }
                        i = i + 1;
                    }
                    s = s + 1;
                }
                r = r + 1;
            }
            q = q + 1;
        }
        p = p + 1;
    }
    return sum;
}

double mvff_o2_magnetic_dss(
    const MvffMol *mol, const double *u_a, const double *u_b)
{
    int n;
    int i;
    int j;
    int k;
    int l;
    double izz;
    double alpha;
    n = mol->nbf;
    izz = 0.0;
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double daa;
            double dab;
            daa = u_a[i] * u_a[j];
            dab = u_a[i] * u_b[j];
            if (fabs(daa) >= 1e-8 || fabs(dab) >= 1e-8) {
                k = 0;
                while (k < n) {
                    l = 0;
                    while (l < n) {
                        double wt;
                        wt = daa * u_b[k] * u_b[l]
                             - dab * u_a[k] * u_b[l];
                        if (fabs(wt) >= 1e-10) {
                            izz = izz + wt * deriv_z_eri_cbf(
                                &mol->bf[i], &mol->bf[j],
                                &mol->bf[k], &mol->bf[l]);
                        }
                        l = l + 1;
                    }
                    k = k + 1;
                }
            }
            j = j + 1;
        }
        i = i + 1;
    }
    alpha = 1.0 / MVFF_C_AU;
    return (3.0 / 16.0) * MVFF_GE * MVFF_GE * alpha * alpha
           * izz * MVFF_HA_TO_CM1;
}
