#include "mvff_types.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void jacobi_rotate(
    int n, double *a, double *v, int p, int q)
{
    double apq;
    double tau;
    double t;
    double c;
    double s;
    double app;
    double aqq;
    int r;
    apq = a[p * n + q];
    if (fabs(apq) >= 1e-15) {
        tau = (a[q * n + q] - a[p * n + p]) / (2.0 * apq);
        if (tau >= 0.0) {
            t = 1.0 / (tau + sqrt(1.0 + tau * tau));
        } else {
            t = -1.0 / (-tau + sqrt(1.0 + tau * tau));
        }
        c = 1.0 / sqrt(1.0 + t * t);
        s = t * c;
        app = a[p * n + p];
        aqq = a[q * n + q];
        a[p * n + p] = app - t * apq;
        a[q * n + q] = aqq + t * apq;
        a[p * n + q] = 0.0;
        a[q * n + p] = 0.0;
        r = 0;
        while (r < n) {
            if (r != p && r != q) {
                double arp;
                double arq;
                arp = a[r * n + p];
                arq = a[r * n + q];
                a[r * n + p] = c * arp - s * arq;
                a[p * n + r] = a[r * n + p];
                a[r * n + q] = s * arp + c * arq;
                a[q * n + r] = a[r * n + q];
            }
            r = r + 1;
        }
        r = 0;
        while (r < n) {
            double vrp;
            double vrq;
            vrp = v[r * n + p];
            vrq = v[r * n + q];
            v[r * n + p] = c * vrp - s * vrq;
            v[r * n + q] = s * vrp + c * vrq;
            r = r + 1;
        }
    }
}

static void sort_eigenpairs(int n, double *w, double *v) {
    int i;
    int j;
    int m;
    int r;
    i = 0;
    while (i < n) {
        m = i;
        j = i + 1;
        while (j < n) {
            if (w[j] < w[m]) {
                m = j;
            }
            j = j + 1;
        }
        if (m != i) {
            double tmp;
            tmp = w[i];
            w[i] = w[m];
            w[m] = tmp;
            r = 0;
            while (r < n) {
                double tv;
                tv = v[r * n + i];
                v[r * n + i] = v[r * n + m];
                v[r * n + m] = tv;
                r = r + 1;
            }
        }
        i = i + 1;
    }
}

void mvff_jacobi(int n, const double *a_in, double *w, double *v) {
    size_t n2;
    double *a;
    int sw;
    int p;
    int q;
    int i;
    n2 = (size_t)n * (size_t)n;
    a = (double *)malloc(n2 * sizeof(double));
    memcpy(a, a_in, n2 * sizeof(double));
    memset(v, 0, n2 * sizeof(double));
    i = 0;
    while (i < n) {
        v[i * n + i] = 1.0;
        i = i + 1;
    }
    sw = 0;
    while (sw < 120) {
        double mx;
        mx = 0.0;
        p = 0;
        while (p < n) {
            q = p + 1;
            while (q < n) {
                double ab;
                ab = fabs(a[p * n + q]);
                if (ab > mx) {
                    mx = ab;
                }
                q = q + 1;
            }
            p = p + 1;
        }
        if (mx < 1e-13) {
            sw = 120;
        } else {
            p = 0;
            while (p < n) {
                q = p + 1;
                while (q < n) {
                    jacobi_rotate(n, a, v, p, q);
                    q = q + 1;
                }
                p = p + 1;
            }
        }
        sw = sw + 1;
    }
    i = 0;
    while (i < n) {
        w[i] = a[i * n + i];
        i = i + 1;
    }
    sort_eigenpairs(n, w, v);
    free(a);
}

void mvff_build_xorth(int n, const double *s_mat, double *x_mat) {
    size_t n2;
    double *sw;
    double *sv;
    int i;
    int j;
    int k;
    n2 = (size_t)n * (size_t)n;
    sw = (double *)malloc((size_t)n * sizeof(double));
    sv = (double *)malloc(n2 * sizeof(double));
    mvff_jacobi(n, s_mat, sw, sv);
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            k = 0;
            while (k < n) {
                if (sw[k] > 1e-10) {
                    s = s + sv[i * n + k] * (1.0 / sqrt(sw[k]))
                            * sv[j * n + k];
                }
                k = k + 1;
            }
            x_mat[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    free(sw);
    free(sv);
}

static void mat_mul(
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

void mvff_solve_gen(
    int n, const double *f_mat, const double *x_mat,
    double *w, double *c_mat)
{
    size_t n2;
    double *tmp;
    double *fp;
    double *v;
    int i;
    int j;
    int k;
    n2 = (size_t)n * (size_t)n;
    tmp = (double *)calloc(n2, sizeof(double));
    fp = (double *)calloc(n2, sizeof(double));
    v = (double *)calloc(n2, sizeof(double));
    mat_mul(n, f_mat, x_mat, tmp);
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            k = 0;
            while (k < n) {
                s = s + x_mat[k * n + i] * tmp[k * n + j];
                k = k + 1;
            }
            fp[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    mvff_jacobi(n, fp, w, v);
    mat_mul(n, x_mat, v, c_mat);
    free(tmp);
    free(fp);
    free(v);
}

static int elim_pivot_col(int n, double m[16][17], int i) {
    int piv;
    int r;
    int c;
    int ok;
    piv = i;
    r = i + 1;
    while (r < n) {
        if (fabs(m[r][i]) > fabs(m[piv][i])) {
            piv = r;
        }
        r = r + 1;
    }
    ok = (fabs(m[piv][i]) >= 1e-14) ? 1 : 0;
    if (ok) {
        double div;
        if (piv != i) {
            c = i;
            while (c <= n) {
                double t;
                t = m[i][c];
                m[i][c] = m[piv][c];
                m[piv][c] = t;
                c = c + 1;
            }
        }
        div = m[i][i];
        c = i;
        while (c <= n) {
            m[i][c] = m[i][c] / div;
            c = c + 1;
        }
    }
    return ok;
}

static void elim_other_rows(int n, double m[16][17], int i) {
    int r;
    int c;
    r = 0;
    while (r < n) {
        if (r != i) {
            double f;
            f = m[r][i];
            c = i;
            while (c <= n) {
                m[r][c] = m[r][c] - f * m[i][c];
                c = c + 1;
            }
        }
        r = r + 1;
    }
}

static int solve_small_lin(
    int n, const double *a, const double *b, double *x)
{
    double m[16][17];
    int i;
    int j;
    int ok;
    ok = 1;
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            m[i][j] = a[i * n + j];
            j = j + 1;
        }
        m[i][n] = b[i];
        i = i + 1;
    }
    i = 0;
    while (i < n && ok) {
        ok = elim_pivot_col(n, m, i);
        if (ok) {
            elim_other_rows(n, m, i);
        }
        i = i + 1;
    }
    if (ok) {
        i = 0;
        while (i < n) {
            x[i] = m[i][n];
            i = i + 1;
        }
    }
    return ok;
}

void mvff_build_fock(
    const MvffMol *mol, const double *p_mat, double *f_mat)
{
    int n;
    size_t n2;
    int i;
    int j;
    int k;
    int l;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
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
                    pkl = p_mat[k * n + l];
                    if (fabs(pkl) >= 1e-14) {
                        size_t idx_j;
                        size_t idx_k;
                        idx_j = ((size_t)i * (size_t)n + (size_t)j)
                                * n2 + (size_t)k * (size_t)n
                                + (size_t)l;
                        idx_k = ((size_t)i * (size_t)n + (size_t)l)
                                * n2 + (size_t)k * (size_t)n
                                + (size_t)j;
                        g = g + pkl * (mol->eri[idx_j]
                                       - 0.5 * mol->eri[idx_k]);
                    }
                    l = l + 1;
                }
                k = k + 1;
            }
            f_mat[i * n + j] = mol->h_mat[i * n + j] + g;
            f_mat[j * n + i] = f_mat[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }
}

static double calc_commutator(
    int n, const double *f_mat, const double *p_mat,
    const double *s_mat, double *err_out)
{
    size_t n2;
    double *fp;
    double norm2;
    int i;
    int j;
    int k;
    n2 = (size_t)n * (size_t)n;
    fp = (double *)malloc(n2 * sizeof(double));
    mat_mul(n, f_mat, p_mat, fp);
    norm2 = 0.0;
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s1;
            double s2;
            double eij;
            s1 = 0.0;
            s2 = 0.0;
            k = 0;
            while (k < n) {
                s1 = s1 + fp[i * n + k] * s_mat[k * n + j];
                s2 = s2 + s_mat[i * n + k] * fp[j * n + k];
                k = k + 1;
            }
            eij = s1 - s2;
            err_out[i * n + j] = eij;
            norm2 = norm2 + eij * eij;
            j = j + 1;
        }
        i = i + 1;
    }
    free(fp);
    return sqrt(norm2);
}

static void apply_diis(
    size_t n2, int nh, double *f_hist[8], double *e_hist[8],
    double *f_mat)
{
    int m;
    double bmat[16 * 16];
    double rhs[16];
    double coef[16];
    int a;
    int b;
    size_t z;
    m = nh + 1;
    a = 0;
    while (a < nh) {
        b = 0;
        while (b < nh) {
            double dot;
            dot = 0.0;
            z = 0;
            while (z < n2) {
                dot = dot + e_hist[a][z] * e_hist[b][z];
                z = z + 1;
            }
            bmat[a * m + b] = dot;
            b = b + 1;
        }
        bmat[a * m + nh] = -1.0;
        bmat[nh * m + a] = -1.0;
        rhs[a] = 0.0;
        a = a + 1;
    }
    bmat[nh * m + nh] = 0.0;
    rhs[nh] = -1.0;
    if (solve_small_lin(m, bmat, rhs, coef)) {
        memset(f_mat, 0, n2 * sizeof(double));
        a = 0;
        while (a < nh) {
            z = 0;
            while (z < n2) {
                f_mat[z] = f_mat[z] + coef[a] * f_hist[a][z];
                z = z + 1;
            }
            a = a + 1;
        }
    }
}

static void build_closed_density(
    int n, int n_occ, const double *c_mat, double damp, double *p_mat)
{
    int i;
    int j;
    int o;
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            o = 0;
            while (o < n_occ) {
                s = s + 2.0 * c_mat[i * n + o] * c_mat[j * n + o];
                o = o + 1;
            }
            p_mat[i * n + j] = damp * p_mat[i * n + j]
                               + (1.0 - damp) * s;
            j = j + 1;
        }
        i = i + 1;
    }
}

static double rhf_energy_val(
    const MvffMol *mol, const double *p_mat, const double *f_mat)
{
    int n;
    double e;
    int i;
    int j;
    n = mol->nbf;
    e = mvff_nuc_rep(mol);
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            e = e + 0.5 * p_mat[i * n + j]
                    * (mol->h_mat[i * n + j] + f_mat[i * n + j]);
            j = j + 1;
        }
        i = i + 1;
    }
    return e;
}

static void alloc_diis_hist(
    size_t n2, double *f_hist[8], double *e_hist[8])
{
    int k;
    k = 0;
    while (k < 8) {
        f_hist[k] = (double *)calloc(n2, sizeof(double));
        e_hist[k] = (double *)calloc(n2, sizeof(double));
        k = k + 1;
    }
}

static void free_diis_hist(double *f_hist[8], double *e_hist[8]) {
    int k;
    k = 0;
    while (k < 8) {
        free(f_hist[k]);
        free(e_hist[k]);
        k = k + 1;
    }
}

static double record_diis_step(
    const MvffMol *mol, const double *f_mat, const double *p_mat,
    int it, int *nh, double *f_hist[8], double *e_hist[8])
{
    int n;
    size_t n2;
    int slot;
    double err;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    slot = ((*nh) < 8) ? (*nh) : (it % 8);
    if ((*nh) < 8) {
        *nh = (*nh) + 1;
    }
    memcpy(f_hist[slot], f_mat, n2 * sizeof(double));
    err = calc_commutator(n, f_mat, p_mat, mol->s_mat, e_hist[slot]);
    return err;
}

double mvff_run_rhf(
    const MvffMol *mol, int n_occ, double *c_out, double *w_out)
{
    int n;
    size_t n2;
    double *x_mat;
    double *p_mat;
    double *f_mat;
    double *c_mat;
    double *w;
    double *f_hist[8];
    double *e_hist[8];
    int nh;
    int it;
    double e_cur;
    double e_old;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    x_mat = (double *)malloc(n2 * sizeof(double));
    mvff_build_xorth(n, mol->s_mat, x_mat);
    p_mat = (double *)calloc(n2, sizeof(double));
    f_mat = (double *)malloc(n2 * sizeof(double));
    c_mat = (double *)malloc(n2 * sizeof(double));
    w = (double *)malloc((size_t)n * sizeof(double));
    alloc_diis_hist(n2, f_hist, e_hist);
    mvff_solve_gen(n, mol->h_mat, x_mat, w, c_mat);
    build_closed_density(n, n_occ, c_mat, 0.0, p_mat);
    nh = 0;
    e_cur = 0.0;
    e_old = 1e9;
    it = 0;
    while (it < 120) {
        double err;
        mvff_build_fock(mol, p_mat, f_mat);
        e_cur = rhf_energy_val(mol, p_mat, f_mat);
        err = record_diis_step(mol, f_mat, p_mat, it, &nh,
                               f_hist, e_hist);
        if (it > 3 && err < 1e-8 && fabs(e_cur - e_old) < 1e-10) {
            it = 120;
        } else {
            e_old = e_cur;
            if (nh >= 2) {
                apply_diis(n2, nh, f_hist, e_hist, f_mat);
            }
            mvff_solve_gen(n, f_mat, x_mat, w, c_mat);
            build_closed_density(
                n, n_occ, c_mat, (it < 3) ? 0.5 : 0.0, p_mat);
        }
        it = it + 1;
    }
    mvff_build_fock(mol, p_mat, f_mat);
    mvff_solve_gen(n, f_mat, x_mat, w, c_mat);
    e_cur = rhf_energy_val(mol, p_mat, f_mat);
    if (c_out != NULL) {
        memcpy(c_out, c_mat, n2 * sizeof(double));
    }
    if (w_out != NULL) {
        memcpy(w_out, w, (size_t)n * sizeof(double));
    }
    free_diis_hist(f_hist, e_hist);
    free(x_mat);
    free(p_mat);
    free(f_mat);
    free(c_mat);
    free(w);
    return e_cur;
}

double mvff_run_rhf_frac(
    const MvffMol *mol, int n_doub, int n_half, double *c_out)
{
    int n;
    size_t n2;
    double *x_mat;
    double *p_mat;
    double *f_mat;
    double *c_mat;
    double *w;
    int it;
    double e_cur;
    double e_old;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    x_mat = (double *)malloc(n2 * sizeof(double));
    mvff_build_xorth(n, mol->s_mat, x_mat);
    p_mat = (double *)calloc(n2, sizeof(double));
    f_mat = (double *)malloc(n2 * sizeof(double));
    c_mat = (double *)malloc(n2 * sizeof(double));
    w = (double *)malloc((size_t)n * sizeof(double));
    mvff_solve_gen(n, mol->h_mat, x_mat, w, c_mat);
    e_cur = 0.0;
    e_old = 1e9;
    it = 0;
    while (it < 60) {
        int i;
        int j;
        int o;
        double damp;
        damp = (it > 0) ? 0.5 : 0.0;
        i = 0;
        while (i < n) {
            j = 0;
            while (j < n) {
                double s;
                s = 0.0;
                o = 0;
                while (o < n_doub) {
                    s = s + 2.0 * c_mat[i * n + o] * c_mat[j * n + o];
                    o = o + 1;
                }
                while (o < n_doub + n_half) {
                    s = s + c_mat[i * n + o] * c_mat[j * n + o];
                    o = o + 1;
                }
                p_mat[i * n + j] = damp * p_mat[i * n + j]
                                   + (1.0 - damp) * s;
                j = j + 1;
            }
            i = i + 1;
        }
        mvff_build_fock(mol, p_mat, f_mat);
        e_cur = rhf_energy_val(mol, p_mat, f_mat);
        mvff_solve_gen(n, f_mat, x_mat, w, c_mat);
        if (it > 5 && fabs(e_cur - e_old) < 1e-9) {
            it = 60;
        }
        e_old = e_cur;
        it = it + 1;
    }
    memcpy(c_out, c_mat, n2 * sizeof(double));
    free(x_mat);
    free(p_mat);
    free(f_mat);
    free(c_mat);
    free(w);
    return e_cur;
}

static void gauss_legendre(int n, double *x, double *w) {
    int m;
    int i;
    m = (n + 1) / 2;
    i = 0;
    while (i < m) {
        double z;
        double pp;
        int it;
        z = cos(MVFF_PI * (i + 0.75) / (n + 0.5));
        pp = 1.0;
        it = 0;
        while (it < 20) {
            double p1;
            double p2;
            double dz;
            int j;
            p1 = 1.0;
            p2 = 0.0;
            j = 1;
            while (j <= n) {
                double p3;
                p3 = p2;
                p2 = p1;
                p1 = ((2.0 * j - 1.0) * z * p2 - (j - 1.0) * p3)
                     / (double)j;
                j = j + 1;
            }
            pp = n * (z * p1 - p2) / (z * z - 1.0);
            dz = p1 / pp;
            z = z - dz;
            if (fabs(dz) < 1e-14) {
                it = 20;
            }
            it = it + 1;
        }
        x[i] = -z;
        x[n - 1 - i] = z;
        w[i] = 2.0 / ((1.0 - z * z) * pp * pp);
        w[n - 1 - i] = w[i];
        i = i + 1;
    }
}

static double becke_cell_wt(
    const MvffMol *mol, int a, double px, double py, double pz)
{
    double psum;
    double pa;
    int b;
    int c;
    double res;
    psum = 0.0;
    pa = 1.0;
    b = 0;
    while (b < mol->natoms) {
        double pb;
        double dx;
        double dy;
        double dz;
        double rb;
        pb = 1.0;
        dx = px - mol->atoms[b].x;
        dy = py - mol->atoms[b].y;
        dz = pz - mol->atoms[b].z;
        rb = sqrt(dx * dx + dy * dy + dz * dz);
        c = 0;
        while (c < mol->natoms) {
            if (c != b) {
                double rc;
                double rbc;
                double mu;
                double g;
                dx = px - mol->atoms[c].x;
                dy = py - mol->atoms[c].y;
                dz = pz - mol->atoms[c].z;
                rc = sqrt(dx * dx + dy * dy + dz * dz);
                dx = mol->atoms[b].x - mol->atoms[c].x;
                dy = mol->atoms[b].y - mol->atoms[c].y;
                dz = mol->atoms[b].z - mol->atoms[c].z;
                rbc = sqrt(dx * dx + dy * dy + dz * dz);
                mu = (rb - rc) / rbc;
                g = 1.5 * mu - 0.5 * mu * mu * mu;
                g = 1.5 * g - 0.5 * g * g * g;
                g = 1.5 * g - 0.5 * g * g * g;
                pb = pb * 0.5 * (1.0 - g);
            }
            c = c + 1;
        }
        if (b == a) {
            pa = pb;
        }
        psum = psum + pb;
        b = b + 1;
    }
    res = (psum > 1e-30) ? (pa / psum) : 0.0;
    return res;
}

static void eval_ao_at_pt(
    const MvffMol *mol, double px, double py, double pz,
    double *ao_row)
{
    int mu;
    mu = 0;
    while (mu < mol->nbf) {
        const MvffBasis *bf;
        double dx;
        double dy;
        double dz;
        double r2;
        double ang;
        double rad;
        int k;
        bf = &mol->bf[mu];
        dx = px - bf->ctr[0];
        dy = py - bf->ctr[1];
        dz = pz - bf->ctr[2];
        r2 = dx * dx + dy * dy + dz * dz;
        ang = 1.0;
        k = 0;
        while (k < bf->ang[0]) {
            ang = ang * dx;
            k = k + 1;
        }
        k = 0;
        while (k < bf->ang[1]) {
            ang = ang * dy;
            k = k + 1;
        }
        k = 0;
        while (k < bf->ang[2]) {
            ang = ang * dz;
            k = k + 1;
        }
        rad = 0.0;
        k = 0;
        while (k < bf->nprim) {
            rad = rad + bf->coef[k] * exp(-bf->expn[k] * r2);
            k = k + 1;
        }
        ao_row[mu] = ang * rad;
        mu = mu + 1;
    }
}

void mvff_init_grid(const MvffMol *mol, MvffGrid *grid) {
    int nr;
    int nt;
    int np;
    double gx[8];
    double gw[8];
    int a;
    int idx;
    nr = 32;
    nt = 8;
    np = 16;
    gauss_legendre(nt, gx, gw);
    grid->npts = mol->natoms * nr * nt * np;
    grid->x = (double *)malloc((size_t)grid->npts * sizeof(double));
    grid->y = (double *)malloc((size_t)grid->npts * sizeof(double));
    grid->z = (double *)malloc((size_t)grid->npts * sizeof(double));
    grid->w = (double *)malloc((size_t)grid->npts * sizeof(double));
    grid->ao = (double *)malloc((size_t)grid->npts
                                * (size_t)mol->nbf * sizeof(double));
    idx = 0;
    a = 0;
    while (a < mol->natoms) {
        double rsc;
        int ir;
        rsc = (mol->atoms[a].z_nuc <= 1) ? 0.6 : 1.0;
        ir = 1;
        while (ir <= nr) {
            double q;
            double r;
            double wr;
            int it;
            q = (double)ir / (double)(nr + 1);
            r = rsc * q * q / ((1.0 - q) * (1.0 - q));
            wr = r * r * (rsc * 2.0 * q / pow(1.0 - q, 3))
                 / (double)(nr + 1);
            it = 0;
            while (it < nt) {
                double ct;
                double st;
                int ip;
                ct = gx[it];
                st = sqrt(1.0 - ct * ct);
                ip = 0;
                while (ip < np) {
                    double phi;
                    double px;
                    double py;
                    double pz;
                    double wraw;
                    phi = 2.0 * MVFF_PI * (ip + 0.5) / (double)np;
                    px = mol->atoms[a].x + r * st * cos(phi);
                    py = mol->atoms[a].y + r * st * sin(phi);
                    pz = mol->atoms[a].z + r * ct;
                    wraw = wr * gw[it] * (2.0 * MVFF_PI / (double)np);
                    grid->x[idx] = px;
                    grid->y[idx] = py;
                    grid->z[idx] = pz;
                    grid->w[idx] = wraw
                        * becke_cell_wt(mol, a, px, py, pz);
                    eval_ao_at_pt(mol, px, py, pz,
                                  &grid->ao[(size_t)idx
                                            * (size_t)mol->nbf]);
                    idx = idx + 1;
                    ip = ip + 1;
                }
                it = it + 1;
            }
            ir = ir + 1;
        }
        a = a + 1;
    }
}

void mvff_free_grid(MvffGrid *grid) {
    free(grid->x);
    free(grid->y);
    free(grid->z);
    free(grid->w);
    free(grid->ao);
}

static void lda_xc_unpol(double rho, double *eps_xc, double *v_xc) {
    if (rho < 1e-18) {
        *eps_xc = 0.0;
        *v_xc = 0.0;
    } else {
        double cx;
        double ex;
        double vx;
        double rs;
        double x;
        double xcap;
        double x0cap;
        double qcap;
        double ec;
        double decdx;
        double vc;
        const double ca = 0.0310907;
        const double x0 = -0.10498;
        const double cb = 3.72744;
        const double cc = 12.9352;
        cx = -0.75 * pow(3.0 / MVFF_PI, 1.0 / 3.0);
        ex = cx * cbrt(rho);
        vx = (4.0 / 3.0) * ex;
        rs = pow(3.0 / (4.0 * MVFF_PI * rho), 1.0 / 3.0);
        x = sqrt(rs);
        xcap = x * x + cb * x + cc;
        x0cap = x0 * x0 + cb * x0 + cc;
        qcap = sqrt(4.0 * cc - cb * cb);
        ec = ca * (log(x * x / xcap)
                   + (2.0 * cb / qcap) * atan(qcap / (2.0 * x + cb))
                   - (cb * x0 / x0cap)
                     * (log((x - x0) * (x - x0) / xcap)
                        + (2.0 * (cb + 2.0 * x0) / qcap)
                          * atan(qcap / (2.0 * x + cb))));
        decdx = ca * (2.0 / x - (2.0 * x + cb) / xcap - cb / xcap
                      - (cb * x0 / x0cap)
                        * (2.0 / (x - x0) - (2.0 * x + cb) / xcap
                           - (cb + 2.0 * x0) / xcap));
        vc = ec - (x / 6.0) * decdx;
        *eps_xc = ex + ec;
        *v_xc = vx + vc;
    }
}

static void build_coulomb_j(
    const MvffMol *mol, const double *p_mat, double *j_mat)
{
    int n;
    size_t n2;
    int i;
    int j;
    int k;
    int l;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            double sj;
            sj = 0.0;
            k = 0;
            while (k < n) {
                l = 0;
                while (l < n) {
                    double pkl;
                    pkl = p_mat[k * n + l];
                    if (fabs(pkl) >= 1e-14) {
                        size_t idx;
                        idx = ((size_t)i * (size_t)n + (size_t)j)
                              * n2 + (size_t)k * (size_t)n
                              + (size_t)l;
                        sj = sj + pkl * mol->eri[idx];
                    }
                    l = l + 1;
                }
                k = k + 1;
            }
            j_mat[i * n + j] = sj;
            j_mat[j * n + i] = sj;
            j = j + 1;
        }
        i = i + 1;
    }
}

static double eval_rho_pt(
    int n, const double *phi, const double *p_mat)
{
    double rho;
    int i;
    int j;
    rho = 0.0;
    i = 0;
    while (i < n) {
        if (fabs(phi[i]) >= 1e-10) {
            double t;
            t = 0.0;
            j = 0;
            while (j < n) {
                t = t + p_mat[i * n + j] * phi[j];
                j = j + 1;
            }
            rho = rho + phi[i] * t;
        }
        i = i + 1;
    }
    return rho;
}

static void accum_vxc_pt(
    int n, double wv, const double *phi, double *vxc)
{
    int i;
    int j;
    i = 0;
    while (i < n) {
        double wpi;
        wpi = wv * phi[i];
        if (fabs(wpi) >= 1e-14) {
            j = i;
            while (j < n) {
                vxc[i * n + j] = vxc[i * n + j] + wpi * phi[j];
                j = j + 1;
            }
        }
        i = i + 1;
    }
}

static double build_vxc_grid(
    const MvffMol *mol, const MvffGrid *grid,
    const double *p_mat, double *vxc)
{
    int n;
    int g;
    int i;
    int j;
    double exc_tot;
    n = mol->nbf;
    memset(vxc, 0, (size_t)n * (size_t)n * sizeof(double));
    exc_tot = 0.0;
    g = 0;
    while (g < grid->npts) {
        double wg;
        wg = grid->w[g];
        if (wg >= 1e-16) {
            const double *phi;
            double rho;
            phi = &grid->ao[(size_t)g * (size_t)n];
            rho = eval_rho_pt(n, phi, p_mat);
            if (rho >= 1e-16) {
                double ex;
                double vx;
                lda_xc_unpol(rho, &ex, &vx);
                exc_tot = exc_tot + wg * rho * ex;
                accum_vxc_pt(n, wg * vx, phi, vxc);
            }
        }
        g = g + 1;
    }
    i = 0;
    while (i < n) {
        j = i + 1;
        while (j < n) {
            vxc[j * n + i] = vxc[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }
    return exc_tot;
}

static void add_level_shift(
    int n, int n_occ, const double *s_mat, const double *c_mat,
    double shift, double *f_mat)
{
    size_t n2;
    double *pv;
    double *sp;
    double *sps;
    int i;
    int j;
    int v;
    size_t z;
    n2 = (size_t)n * (size_t)n;
    pv = (double *)calloc(n2, sizeof(double));
    sp = (double *)calloc(n2, sizeof(double));
    sps = (double *)calloc(n2, sizeof(double));
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            double s;
            s = 0.0;
            v = n_occ;
            while (v < n) {
                s = s + c_mat[i * n + v] * c_mat[j * n + v];
                v = v + 1;
            }
            pv[i * n + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    mat_mul(n, s_mat, pv, sp);
    mat_mul(n, sp, s_mat, sps);
    z = 0;
    while (z < n2) {
        f_mat[z] = f_mat[z] + shift * sps[z];
        z = z + 1;
    }
    free(pv);
    free(sp);
    free(sps);
}

static double eval_rks_fock(
    const MvffMol *mol, const MvffGrid *grid,
    const double *p_mat, double *j_mat, double *vxc, double *f_mat)
{
    size_t n2;
    size_t z;
    double exc;
    double e_cur;
    n2 = (size_t)mol->nbf * (size_t)mol->nbf;
    build_coulomb_j(mol, p_mat, j_mat);
    exc = build_vxc_grid(mol, grid, p_mat, vxc);
    e_cur = mvff_nuc_rep(mol) + exc;
    z = 0;
    while (z < n2) {
        f_mat[z] = mol->h_mat[z] + j_mat[z] + vxc[z];
        e_cur = e_cur + p_mat[z] * (mol->h_mat[z] + 0.5 * j_mat[z]);
        z = z + 1;
    }
    return e_cur;
}

double mvff_run_rks_lda(
    const MvffMol *mol, const MvffGrid *grid, int n_occ)
{
    int n;
    size_t n2;
    double *x_mat;
    double *p_mat;
    double *f_mat;
    double *j_mat;
    double *vxc;
    double *c_mat;
    double *w;
    double *f_hist[8];
    double *e_hist[8];
    int nh;
    int it;
    double e_cur;
    double e_old;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    x_mat = (double *)malloc(n2 * sizeof(double));
    mvff_build_xorth(n, mol->s_mat, x_mat);
    p_mat = (double *)calloc(n2, sizeof(double));
    f_mat = (double *)malloc(n2 * sizeof(double));
    j_mat = (double *)malloc(n2 * sizeof(double));
    vxc = (double *)malloc(n2 * sizeof(double));
    c_mat = (double *)malloc(n2 * sizeof(double));
    w = (double *)malloc((size_t)n * sizeof(double));
    alloc_diis_hist(n2, f_hist, e_hist);
    mvff_solve_gen(n, mol->h_mat, x_mat, w, c_mat);
    build_closed_density(n, n_occ, c_mat, 0.0, p_mat);
    nh = 0;
    e_cur = 0.0;
    e_old = 1e9;
    it = 0;
    while (it < 100) {
        double err;
        e_cur = eval_rks_fock(mol, grid, p_mat, j_mat, vxc, f_mat);
        err = record_diis_step(mol, f_mat, p_mat, it, &nh,
                               f_hist, e_hist);
        if (it > 3 && err < 1e-7 && fabs(e_cur - e_old) < 1e-9) {
            it = 100;
        } else {
            e_old = e_cur;
            if (nh >= 2) {
                apply_diis(n2, nh, f_hist, e_hist, f_mat);
            }
            if (it > 1) {
                add_level_shift(n, n_occ, mol->s_mat, c_mat,
                                0.35, f_mat);
            }
            mvff_solve_gen(n, f_mat, x_mat, w, c_mat);
            build_closed_density(
                n, n_occ, c_mat, (it < 4) ? 0.5 : 0.0, p_mat);
        }
        it = it + 1;
    }
    free_diis_hist(f_hist, e_hist);
    free(x_mat);
    free(p_mat);
    free(f_mat);
    free(j_mat);
    free(vxc);
    free(c_mat);
    free(w);
    return e_cur;
}

static void rotate_boys_pair(
    int n, int m, int start, int i, int j, double phi,
    double *c_mat, double *rx, double *ry, double *rz)
{
    double cs;
    double sn;
    int mu;
    int k;
    int d;
    double *mats[3];
    cs = cos(phi);
    sn = sin(phi);
    mu = 0;
    while (mu < n) {
        double ci;
        double cj;
        ci = c_mat[mu * n + start + i];
        cj = c_mat[mu * n + start + j];
        c_mat[mu * n + start + i] = cs * ci + sn * cj;
        c_mat[mu * n + start + j] = -sn * ci + cs * cj;
        mu = mu + 1;
    }
    mats[0] = rx;
    mats[1] = ry;
    mats[2] = rz;
    d = 0;
    while (d < 3) {
        double *r;
        r = mats[d];
        k = 0;
        while (k < m) {
            double ki;
            double kj;
            ki = r[k * m + i];
            kj = r[k * m + j];
            r[k * m + i] = cs * ki + sn * kj;
            r[k * m + j] = -sn * ki + cs * kj;
            k = k + 1;
        }
        k = 0;
        while (k < m) {
            double ik;
            double jk;
            ik = r[i * m + k];
            jk = r[j * m + k];
            r[i * m + k] = cs * ik + sn * jk;
            r[j * m + k] = -sn * ik + cs * jk;
            k = k + 1;
        }
        d = d + 1;
    }
}

static void build_dipole_mo_block(
    const MvffMol *mol, const double *c_mat, int start, int m,
    double *rx, double *ry, double *rz)
{
    int n;
    int p;
    int q;
    int i;
    int j;
    n = mol->nbf;
    p = 0;
    while (p < m) {
        q = p;
        while (q < m) {
            double sx;
            double sy;
            double sz;
            sx = 0.0;
            sy = 0.0;
            sz = 0.0;
            i = 0;
            while (i < n) {
                double ci;
                ci = c_mat[i * n + start + p];
                j = 0;
                while (j < n) {
                    double cij;
                    cij = ci * c_mat[j * n + start + q];
                    sx = sx + cij * mol->dx_mat[i * n + j];
                    sy = sy + cij * mol->dy_mat[i * n + j];
                    sz = sz + cij * mol->dz_mat[i * n + j];
                    j = j + 1;
                }
                i = i + 1;
            }
            rx[p * m + q] = sx;
            rx[q * m + p] = sx;
            ry[p * m + q] = sy;
            ry[q * m + p] = sy;
            rz[p * m + q] = sz;
            rz[q * m + p] = sz;
            q = q + 1;
        }
        p = p + 1;
    }
}

static double boys_sweep(
    int n, int m, int start, double *c_mat,
    double *rx, double *ry, double *rz)
{
    double max_a;
    int p;
    int q;
    max_a = 0.0;
    p = 0;
    while (p < m) {
        q = p + 1;
        while (q < m) {
            double dx;
            double dy;
            double dz;
            double rix;
            double riy;
            double riz;
            double av;
            double bv;
            double phi;
            dx = rx[p * m + p] - rx[q * m + q];
            dy = ry[p * m + p] - ry[q * m + q];
            dz = rz[p * m + p] - rz[q * m + q];
            rix = rx[p * m + q];
            riy = ry[p * m + q];
            riz = rz[p * m + q];
            av = rix * rix + riy * riy + riz * riz
                 - 0.25 * (dx * dx + dy * dy + dz * dz);
            bv = dx * rix + dy * riy + dz * riz;
            phi = 0.25 * atan2(bv, -av);
            if (fabs(phi) >= 1e-11) {
                if (fabs(phi) > max_a) {
                    max_a = fabs(phi);
                }
                rotate_boys_pair(
                    n, m, start, p, q, phi, c_mat, rx, ry, rz);
            }
            q = q + 1;
        }
        p = p + 1;
    }
    return max_a;
}

void mvff_boys_localize(
    const MvffMol *mol, double *c_mat, int start, int end)
{
    int m;
    m = end - start;
    if (m > 1) {
        double *rx;
        double *ry;
        double *rz;
        int sw;
        rx = (double *)calloc((size_t)m * (size_t)m, sizeof(double));
        ry = (double *)calloc((size_t)m * (size_t)m, sizeof(double));
        rz = (double *)calloc((size_t)m * (size_t)m, sizeof(double));
        build_dipole_mo_block(mol, c_mat, start, m, rx, ry, rz);
        sw = 0;
        while (sw < 80) {
            double max_a;
            max_a = boys_sweep(mol->nbf, m, start, c_mat, rx, ry, rz);
            if (max_a < 1e-10) {
                sw = 80;
            }
            sw = sw + 1;
        }
        free(rx);
        free(ry);
        free(rz);
    }
}

static double orb_min_nuc_dist(
    const MvffMol *mol, const double *c_mat, int col)
{
    int n;
    double cx;
    double cy;
    double cz;
    double dmin;
    int i;
    int j;
    int a;
    n = mol->nbf;
    cx = 0.0;
    cy = 0.0;
    cz = 0.0;
    i = 0;
    while (i < n) {
        double ci;
        ci = c_mat[i * n + col];
        j = 0;
        while (j < n) {
            double cij;
            cij = ci * c_mat[j * n + col];
            cx = cx + cij * mol->dx_mat[i * n + j];
            cy = cy + cij * mol->dy_mat[i * n + j];
            cz = cz + cij * mol->dz_mat[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }
    dmin = 1e9;
    a = 0;
    while (a < mol->natoms) {
        double dx;
        double dy;
        double dz;
        double d;
        dx = cx - mol->atoms[a].x;
        dy = cy - mol->atoms[a].y;
        dz = cz - mol->atoms[a].z;
        d = sqrt(dx * dx + dy * dy + dz * dz);
        if (d < dmin) {
            dmin = d;
        }
        a = a + 1;
    }
    return dmin;
}

static void sort_loc_by_nuc_dist(
    const MvffMol *mol, double *c_mat, int start, int end)
{
    int n;
    int m;
    double dist[MVFF_MAX_BF];
    int i;
    int j;
    n = mol->nbf;
    m = end - start;
    i = 0;
    while (i < m) {
        dist[i] = orb_min_nuc_dist(mol, c_mat, start + i);
        i = i + 1;
    }
    i = 0;
    while (i < m) {
        int mn;
        mn = i;
        j = i + 1;
        while (j < m) {
            if (dist[j] < dist[mn]) {
                mn = j;
            }
            j = j + 1;
        }
        if (mn != i) {
            double td;
            int mu;
            td = dist[i];
            dist[i] = dist[mn];
            dist[mn] = td;
            mu = 0;
            while (mu < n) {
                double t;
                t = c_mat[mu * n + start + i];
                c_mat[mu * n + start + i] = c_mat[mu * n + start + mn];
                c_mat[mu * n + start + mn] = t;
                mu = mu + 1;
            }
        }
        i = i + 1;
    }
}

static void rotate_virt_block(
    int n, int v0, int nv, const double *u_mat, double *c_mat)
{
    double *vnew;
    int i;
    int j;
    int k;
    vnew = (double *)calloc((size_t)n * (size_t)nv, sizeof(double));
    i = 0;
    while (i < n) {
        j = 0;
        while (j < nv) {
            double s;
            s = 0.0;
            k = 0;
            while (k < nv) {
                s = s + c_mat[i * n + v0 + k] * u_mat[k * nv + j];
                k = k + 1;
            }
            vnew[i * nv + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    i = 0;
    while (i < n) {
        j = 0;
        while (j < nv) {
            c_mat[i * n + v0 + j] = vnew[i * nv + j];
            j = j + 1;
        }
        i = i + 1;
    }
    free(vnew);
}

static int collect_val_ao_idx(const MvffMol *mol, int *vidx) {
    int atom_cnt[MVFF_MAX_ATOMS];
    int nval;
    int i;
    memset(atom_cnt, 0, sizeof(atom_cnt));
    nval = 0;
    i = 0;
    while (i < mol->nbf) {
        int a;
        int cap;
        a = mol->bf[i].atom_idx;
        cap = (mol->atoms[a].z_nuc <= 2) ? 1 : 5;
        if (atom_cnt[a] < cap) {
            vidx[nval] = i;
            nval = nval + 1;
        }
        atom_cnt[a] = atom_cnt[a] + 1;
        i = i + 1;
    }
    return nval;
}

static void build_val_sinv(
    const MvffMol *mol, const int *vidx, int nval, double *sv_inv)
{
    int n;
    double *sv;
    double *sw;
    double *svec;
    int i;
    int j;
    int k;
    n = mol->nbf;
    sv = (double *)calloc((size_t)nval * (size_t)nval, sizeof(double));
    sw = (double *)malloc((size_t)nval * sizeof(double));
    svec = (double *)malloc((size_t)nval * (size_t)nval
                            * sizeof(double));
    i = 0;
    while (i < nval) {
        j = 0;
        while (j < nval) {
            sv[i * nval + j] = mol->s_mat[vidx[i] * n + vidx[j]];
            j = j + 1;
        }
        i = i + 1;
    }
    mvff_jacobi(nval, sv, sw, svec);
    i = 0;
    while (i < nval) {
        j = 0;
        while (j < nval) {
            double s;
            s = 0.0;
            k = 0;
            while (k < nval) {
                if (sw[k] > 1e-8) {
                    s = s + svec[i * nval + k] * (1.0 / sw[k])
                            * svec[j * nval + k];
                }
                k = k + 1;
            }
            sv_inv[i * nval + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    free(sv);
    free(sw);
    free(svec);
}

static void build_val_proj(
    const MvffMol *mol, const double *c_mat, const int *vidx,
    const double *sv_inv, int nval, int v_start, int nv, double *proj)
{
    int n;
    double *sc;
    int i;
    int j;
    int k;
    n = mol->nbf;
    sc = (double *)calloc((size_t)nval * (size_t)nv, sizeof(double));
    i = 0;
    while (i < nval) {
        j = 0;
        while (j < nv) {
            double s;
            s = 0.0;
            k = 0;
            while (k < n) {
                s = s + mol->s_mat[vidx[i] * n + k]
                        * c_mat[k * n + v_start + j];
                k = k + 1;
            }
            sc[i * nv + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    i = 0;
    while (i < nv) {
        j = i;
        while (j < nv) {
            double s;
            int m1;
            int m2;
            s = 0.0;
            m1 = 0;
            while (m1 < nval) {
                m2 = 0;
                while (m2 < nval) {
                    s = s + sc[m1 * nv + i] * sv_inv[m1 * nval + m2]
                            * sc[m2 * nv + j];
                    m2 = m2 + 1;
                }
                m1 = m1 + 1;
            }
            proj[i * nv + j] = -s;
            proj[j * nv + i] = -s;
            j = j + 1;
        }
        i = i + 1;
    }
    free(sc);
}

void mvff_order_valence_virt(
    const MvffMol *mol, double *c_mat, int v_start)
{
    int n;
    int nv;
    n = mol->nbf;
    nv = n - v_start;
    if (nv > 1) {
        int vidx[MVFF_MAX_BF];
        int nval;
        double *sv_inv;
        double *proj;
        double *pw;
        double *pvec;
        nval = collect_val_ao_idx(mol, vidx);
        sv_inv = (double *)calloc((size_t)nval * (size_t)nval,
                                  sizeof(double));
        proj = (double *)calloc((size_t)nv * (size_t)nv,
                                sizeof(double));
        pw = (double *)malloc((size_t)nv * sizeof(double));
        pvec = (double *)malloc((size_t)nv * (size_t)nv
                                * sizeof(double));
        build_val_sinv(mol, vidx, nval, sv_inv);
        build_val_proj(mol, c_mat, vidx, sv_inv, nval,
                       v_start, nv, proj);
        mvff_jacobi(nv, proj, pw, pvec);
        rotate_virt_block(n, v_start, nv, pvec, c_mat);
        free(sv_inv);
        free(proj);
        free(pw);
        free(pvec);
    }
}

static void build_occ_exchange_ao(
    const MvffMol *mol, const double *c_mat, int occ_idx, double *k_ao)
{
    int n;
    size_t n2;
    double *d_ao;
    int i;
    int j;
    int p;
    int q;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    d_ao = (double *)calloc(n2, sizeof(double));
    i = 0;
    while (i < n) {
        j = 0;
        while (j < n) {
            d_ao[i * n + j] = c_mat[i * n + occ_idx]
                              * c_mat[j * n + occ_idx];
            j = j + 1;
        }
        i = i + 1;
    }
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            double sk;
            sk = 0.0;
            p = 0;
            while (p < n) {
                q = 0;
                while (q < n) {
                    double dpq;
                    dpq = d_ao[p * n + q];
                    if (fabs(dpq) >= 1e-14) {
                        size_t ix;
                        ix = ((size_t)i * (size_t)n + (size_t)q) * n2
                             + (size_t)p * (size_t)n + (size_t)j;
                        sk = sk + dpq * mol->eri[ix];
                    }
                    q = q + 1;
                }
                p = p + 1;
            }
            k_ao[i * n + j] = sk;
            k_ao[j * n + i] = sk;
            j = j + 1;
        }
        i = i + 1;
    }
    free(d_ao);
}

static void build_virt_ksub(
    int n, int v0, int nrem, const double *k_ao, const double *c_mat,
    double *ksub)
{
    double *tmp;
    int i;
    int j;
    int p;
    int q;
    tmp = (double *)calloc((size_t)n * (size_t)nrem, sizeof(double));
    i = 0;
    while (i < n) {
        p = 0;
        while (p < nrem) {
            double s;
            s = 0.0;
            j = 0;
            while (j < n) {
                s = s + k_ao[i * n + j] * c_mat[j * n + v0 + p];
                j = j + 1;
            }
            tmp[i * nrem + p] = s;
            p = p + 1;
        }
        i = i + 1;
    }
    p = 0;
    while (p < nrem) {
        q = p;
        while (q < nrem) {
            double s;
            s = 0.0;
            i = 0;
            while (i < n) {
                s = s + c_mat[i * n + v0 + p] * tmp[i * nrem + q];
                i = i + 1;
            }
            ksub[p * nrem + q] = -s;
            ksub[q * nrem + p] = -s;
            q = q + 1;
        }
        p = p + 1;
    }
    free(tmp);
}

static void pick_max_k_virt(
    const MvffMol *mol, double *c_mat, int occ_idx, int v0)
{
    int n;
    int nrem;
    n = mol->nbf;
    nrem = n - v0;
    if (nrem > 1) {
        double *k_ao;
        double *ksub;
        double *kw;
        double *kv;
        k_ao = (double *)calloc((size_t)n * (size_t)n, sizeof(double));
        ksub = (double *)calloc((size_t)nrem * (size_t)nrem,
                                sizeof(double));
        kw = (double *)malloc((size_t)nrem * sizeof(double));
        kv = (double *)malloc((size_t)nrem * (size_t)nrem
                              * sizeof(double));
        build_occ_exchange_ao(mol, c_mat, occ_idx, k_ao);
        build_virt_ksub(n, v0, nrem, k_ao, c_mat, ksub);
        mvff_jacobi(nrem, ksub, kw, kv);
        rotate_virt_block(n, v0, nrem, kv, c_mat);
        free(k_ao);
        free(ksub);
        free(kw);
        free(kv);
    }
}

void mvff_select_valence_active(
    const MvffMol *mol, double *c_mat,
    int n_core, int n_occ, int n_act_occ, int n_act_virt, int do_loc)
{
    int nc;
    int npick;
    int k;
    nc = n_occ - n_act_occ;
    if (do_loc && (n_occ - n_core) > 1) {
        mvff_boys_localize(mol, c_mat, n_core, n_occ);
        sort_loc_by_nuc_dist(mol, c_mat, n_core, n_occ);
    }
    npick = (n_act_virt < n_act_occ) ? n_act_virt : n_act_occ;
    k = 0;
    while (k < npick) {
        pick_max_k_virt(mol, c_mat, nc + k, n_occ + k);
        k = k + 1;
    }
}
