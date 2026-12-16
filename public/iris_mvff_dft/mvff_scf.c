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

static void mvff_build_fock(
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

