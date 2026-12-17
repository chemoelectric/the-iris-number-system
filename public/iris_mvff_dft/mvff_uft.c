/*
 * mvff_uft.c
 *
 * Pure Unified Field Theory (Master Field Equation D F = J in 6D CGA
 * on discrete grid G_N) and Jaynesian Maximum Entropy (MaxEnt)
 * Multivector Field Functional (MV-FF) solver.
 *
 * Four parameter-free pillars:
 *   1. Maxwell standing-wave cavity gradient + Gauss nuclear potential
 *   2. Jaynesian MaxEnt two-vortex direct-contact distribution
 *      P_2^||(x1, x2) = rho_s(x1) rho_s(x2) - Gamma_s(x1, x2)^2
 *      satisfying P_2^||(x, x) = 0 and zero self-interaction
 *   3. Classical Maxwell Casimir-Polder dynamic multipole fluctuation
 *      + 3D Biot-Savart magnetic dipolar coupling D_SS
 *   4. Finite-temperature Jaynesian MaxEnt equilibrium thermodynamics
 */

#include "mvff_types.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int n;
    int n_up;
    int n_dn;
    double *x_mat;
    double *p_u;
    double *p_d;
    double *p_t;
    double *f_u;
    double *f_d;
    double *c_u;
    double *c_d;
    double *w_u;
    double *w_d;
} UftWork;

static void alloc_uft_work(UftWork *wk, int n, int n_up, int n_dn) {
    size_t n2;
    wk->n = n;
    wk->n_up = n_up;
    wk->n_dn = n_dn;
    n2 = (size_t)n * (size_t)n;
    wk->x_mat = (double *)malloc(n2 * sizeof(double));
    wk->p_u = (double *)calloc(n2, sizeof(double));
    wk->p_d = (double *)calloc(n2, sizeof(double));
    wk->p_t = (double *)calloc(n2, sizeof(double));
    wk->f_u = (double *)calloc(n2, sizeof(double));
    wk->f_d = (double *)calloc(n2, sizeof(double));
    wk->c_u = (double *)calloc(n2, sizeof(double));
    wk->c_d = (double *)calloc(n2, sizeof(double));
    wk->w_u = (double *)calloc((size_t)n, sizeof(double));
    wk->w_d = (double *)calloc((size_t)n, sizeof(double));
}

static void free_uft_work(UftWork *wk) {
    free(wk->x_mat);
    free(wk->p_u);
    free(wk->p_d);
    free(wk->p_t);
    free(wk->f_u);
    free(wk->f_d);
    free(wk->c_u);
    free(wk->c_d);
    free(wk->w_u);
    free(wk->w_d);
}

static int pack_sym_density(
    int n, const double *p_mat, int *nz_idx, double *nz_val)
{
    int nnz;
    int k;
    int l;
    nnz = 0;
    k = 0;
    while (k < n) {
        double d;
        d = p_mat[k * n + k];
        if (fabs(d) >= 1e-13) {
            nz_idx[nnz] = k * n + k;
            nz_val[nnz] = d;
            nnz = nnz + 1;
        }
        l = k + 1;
        while (l < n) {
            double v;
            v = 2.0 * p_mat[k * n + l];
            if (fabs(v) >= 1e-13) {
                nz_idx[nnz] = k * n + l;
                nz_val[nnz] = v;
                nnz = nnz + 1;
            }
            l = l + 1;
        }
        k = k + 1;
    }
    return nnz;
}

static void accum_gauss_coulomb(
    const MvffMol *mol, int nnz, const int *nz_idx,
    const double *nz_val, double *f_s)
{
    int n;
    size_t n2;
    int i;
    int j;
    int z;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    i = 0;
    while (i < n) {
        j = i;
        while (j < n) {
            const double *row;
            double sj;
            row = mol->eri + (size_t)(i * n + j) * n2;
            sj = 0.0;
            z = 0;
            while (z < nnz) {
                sj = sj + row[nz_idx[z]] * nz_val[z];
                z = z + 1;
            }
            f_s[i * n + j] = f_s[i * n + j] + sj;
            j = j + 1;
        }
        i = i + 1;
    }
}

static void accum_contact_exclusion(
    const MvffMol *mol, const double *p_s, double *f_s)
{
    int n;
    size_t n2;
    int i;
    int l;
    int k;
    int j;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    i = 0;
    while (i < n) {
        l = 0;
        while (l < n) {
            const double *row;
            row = mol->eri + (size_t)(i * n + l) * n2;
            k = 0;
            while (k < n) {
                double pkl;
                pkl = p_s[k * n + l];
                if (fabs(pkl) >= 1e-13) {
                    const double *rrow;
                    rrow = row + (size_t)k * (size_t)n;
                    j = i;
                    while (j < n) {
                        f_s[i * n + j] = f_s[i * n + j] - pkl * rrow[j];
                        j = j + 1;
                    }
                }
                k = k + 1;
            }
            l = l + 1;
        }
        i = i + 1;
    }
}

static void build_chan_op(
    const MvffMol *mol, const double *p_tot, const double *p_s,
    double *f_s)
{
    int n;
    size_t n2;
    int nz_idx[MVFF_MAX_BF * MVFF_MAX_BF];
    double nz_val[MVFF_MAX_BF * MVFF_MAX_BF];
    int nnz;
    int i;
    int j;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    memcpy(f_s, mol->h_mat, n2 * sizeof(double));
    nnz = pack_sym_density(n, p_tot, nz_idx, nz_val);
    accum_gauss_coulomb(mol, nnz, nz_idx, nz_val, f_s);
    accum_contact_exclusion(mol, p_s, f_s);
    i = 0;
    while (i < n) {
        j = i + 1;
        while (j < n) {
            f_s[j * n + i] = f_s[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }
}

static void build_chan_density(
    int n, int ns, const double *c_mat, double damp, double *p_mat)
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
            while (o < ns) {
                s = s + c_mat[i * n + o] * c_mat[j * n + o];
                o = o + 1;
            }
            p_mat[i * n + j] = damp * p_mat[i * n + j]
                               + (1.0 - damp) * s;
            j = j + 1;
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

static double calc_chan_err(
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
    mat_mul_sq(n, f_mat, p_mat, fp);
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
    return norm2;
}

static int elim_lin_col(int n, double m[12][13], int i) {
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

static void elim_lin_rows(int n, double m[12][13], int i) {
    int r;
    int c;
    r = 0;
    while (r < n) {
        if (r != i) {
            double fac;
            fac = m[r][i];
            c = i;
            while (c <= n) {
                m[r][c] = m[r][c] - fac * m[i][c];
                c = c + 1;
            }
        }
        r = r + 1;
    }
}

static int solve_diis_lin(
    int n, const double *a, const double *b, double *x)
{
    double m[12][13];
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
        ok = elim_lin_col(n, m, i);
        if (ok) {
            elim_lin_rows(n, m, i);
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

static void apply_dual_diis(
    size_t n2, int nh, double *fu_h[8], double *fd_h[8],
    double *eu_h[8], double *ed_h[8], double *f_u, double *f_d)
{
    int m;
    double bmat[12 * 12];
    double rhs[12];
    double coef[12];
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
                dot = dot + eu_h[a][z] * eu_h[b][z]
                      + ed_h[a][z] * ed_h[b][z];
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
    if (solve_diis_lin(m, bmat, rhs, coef)) {
        memset(f_u, 0, n2 * sizeof(double));
        memset(f_d, 0, n2 * sizeof(double));
        a = 0;
        while (a < nh) {
            z = 0;
            while (z < n2) {
                f_u[z] = f_u[z] + coef[a] * fu_h[a][z];
                f_d[z] = f_d[z] + coef[a] * fd_h[a][z];
                z = z + 1;
            }
            a = a + 1;
        }
    }
}

static int pick_next_uncolored(
    const MvffMol *mol, const double *col, int *parent_out)
{
    int na;
    int a;
    int b;
    int best_u;
    int best_c;
    double dmin;
    na = mol->natoms;
    best_u = -1;
    best_c = -1;
    dmin = 1e9;
    a = 0;
    while (a < na) {
        if (col[a] == 0.0) {
            b = 0;
            while (b < na) {
                if (col[b] != 0.0) {
                    double dx;
                    double dy;
                    double dz;
                    double d;
                    dx = mol->atoms[a].x - mol->atoms[b].x;
                    dy = mol->atoms[a].y - mol->atoms[b].y;
                    dz = mol->atoms[a].z - mol->atoms[b].z;
                    d = sqrt(dx * dx + dy * dy + dz * dz);
                    if (d < dmin) {
                        dmin = d;
                        best_u = a;
                        best_c = b;
                    }
                }
                b = b + 1;
            }
        }
        a = a + 1;
    }
    *parent_out = best_c;
    return best_u;
}

static void assign_atom_colors(const MvffMol *mol, double *col) {
    int na;
    int a;
    int step;
    na = mol->natoms;
    a = 0;
    while (a < na) {
        col[a] = 0.0;
        a = a + 1;
    }
    if (na > 0) {
        col[0] = -1.0;
    }
    step = 0;
    while (step < na) {
        int par;
        int nxt;
        nxt = pick_next_uncolored(mol, col, &par);
        if (nxt >= 0 && par >= 0) {
            col[nxt] = -col[par];
        }
        step = step + 1;
    }
}

static int neutral_atom_unpaired(int z) {
    int unp;
    unp = 0;
    if (z == 1 || z == 3 || z == 9) {
        unp = 1;
    } else if (z == 6 || z == 8) {
        unp = 2;
    } else if (z == 7) {
        unp = 3;
    }
    return unp;
}

static void solve_atom_sad_block(
    int z, int nb, int nu_a, int nd_a, double *pu_out, double *pd_out)
{
    MvffMol am;
    int add_d;
    memset(&am, 0, sizeof(am));
    am.natoms = 1;
    am.atoms[0].z_nuc = z;
    add_d = (nb > 15 || (z == 2 && nb > 5)) ? 1 : 0;
    mvff_init_mol(&am, add_d, NULL);
    if (am.nbf == nb) {
        UftWork aw;
        size_t m2;
        int it;
        size_t k;
        m2 = (size_t)nb * (size_t)nb;
        alloc_uft_work(&aw, nb, nu_a, nd_a);
        mvff_build_xorth(nb, am.s_mat, aw.x_mat);
        mvff_solve_gen(nb, am.h_mat, aw.x_mat, aw.w_u, aw.c_u);
        memcpy(aw.c_d, aw.c_u, m2 * sizeof(double));
        build_chan_density(nb, nu_a, aw.c_u, 0.0, aw.p_u);
        build_chan_density(nb, nd_a, aw.c_d, 0.0, aw.p_d);
        it = 0;
        while (it < 18) {
            k = 0;
            while (k < m2) {
                aw.p_t[k] = aw.p_u[k] + aw.p_d[k];
                k = k + 1;
            }
            build_chan_op(&am, aw.p_t, aw.p_u, aw.f_u);
            build_chan_op(&am, aw.p_t, aw.p_d, aw.f_d);
            mvff_solve_gen(nb, aw.f_u, aw.x_mat, aw.w_u, aw.c_u);
            mvff_solve_gen(nb, aw.f_d, aw.x_mat, aw.w_d, aw.c_d);
            build_chan_density(nb, nu_a, aw.c_u, 0.3, aw.p_u);
            build_chan_density(nb, nd_a, aw.c_d, 0.3, aw.p_d);
            it = it + 1;
        }
        memcpy(pu_out, aw.p_u, m2 * sizeof(double));
        memcpy(pd_out, aw.p_d, m2 * sizeof(double));
        free_uft_work(&aw);
    }
    mvff_free_mol(&am);
}

static void init_sad_densities(
    const MvffMol *mol, int break_sym, double *p_u, double *p_d)
{
    int n;
    size_t n2;
    double col[MVFF_MAX_ATOMS];
    int a;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    memset(p_u, 0, n2 * sizeof(double));
    memset(p_d, 0, n2 * sizeof(double));
    assign_atom_colors(mol, col);
    a = 0;
    while (a < mol->natoms) {
        int idx[MVFF_MAX_BF];
        int nb;
        int mu;
        nb = 0;
        mu = 0;
        while (mu < n) {
            if (mol->bf[mu].atom_idx == a) {
                idx[nb] = mu;
                nb = nb + 1;
            }
            mu = mu + 1;
        }
        if (nb > 0) {
            int z;
            int unp;
            int nu_a;
            int nd_a;
            double *pu_a;
            double *pd_a;
            int i;
            int j;
            z = mol->atoms[a].z_nuc;
            unp = neutral_atom_unpaired(z);
            nu_a = (z + unp) / 2;
            nd_a = (z - unp) / 2;
            if (break_sym && col[a] < 0.0) {
                int tmp;
                tmp = nu_a;
                nu_a = nd_a;
                nd_a = tmp;
            }
            pu_a = (double *)calloc((size_t)nb * (size_t)nb,
                                    sizeof(double));
            pd_a = (double *)calloc((size_t)nb * (size_t)nb,
                                    sizeof(double));
            solve_atom_sad_block(z, nb, nu_a, nd_a, pu_a, pd_a);
            i = 0;
            while (i < nb) {
                j = 0;
                while (j < nb) {
                    p_u[idx[i] * n + idx[j]] = pu_a[i * nb + j];
                    p_d[idx[i] * n + idx[j]] = pd_a[i * nb + j];
                    j = j + 1;
                }
                i = i + 1;
            }
            free(pu_a);
            free(pd_a);
        }
        a = a + 1;
    }
}

static void alloc_dual_diis(
    size_t n2, double *fu_h[8], double *fd_h[8],
    double *eu_h[8], double *ed_h[8])
{
    int k;
    k = 0;
    while (k < 8) {
        fu_h[k] = (double *)calloc(n2, sizeof(double));
        fd_h[k] = (double *)calloc(n2, sizeof(double));
        eu_h[k] = (double *)calloc(n2, sizeof(double));
        ed_h[k] = (double *)calloc(n2, sizeof(double));
        k = k + 1;
    }
}

static void free_dual_diis(
    double *fu_h[8], double *fd_h[8],
    double *eu_h[8], double *ed_h[8])
{
    int k;
    k = 0;
    while (k < 8) {
        free(fu_h[k]);
        free(fd_h[k]);
        free(eu_h[k]);
        free(ed_h[k]);
        k = k + 1;
    }
}

static double eval_uft_stat_energy(
    const MvffMol *mol, const UftWork *wk)
{
    size_t n2;
    size_t k;
    double e_val;
    n2 = (size_t)wk->n * (size_t)wk->n;
    e_val = mvff_nuc_rep(mol);
    k = 0;
    while (k < n2) {
        e_val = e_val + 0.5 * wk->p_u[k]
                * (mol->h_mat[k] + wk->f_u[k]);
        e_val = e_val + 0.5 * wk->p_d[k]
                * (mol->h_mat[k] + wk->f_d[k]);
        k = k + 1;
    }
    return e_val;
}

static void uft_init_guess(
    const MvffMol *mol, UftWork *wk, int break_sym, int force_paired)
{
    size_t n2;
    n2 = (size_t)wk->n * (size_t)wk->n;
    mvff_build_xorth(wk->n, mol->s_mat, wk->x_mat);
    if (break_sym && !force_paired && mol->natoms >= 2) {
        init_sad_densities(mol, 1, wk->p_u, wk->p_d);
    } else {
        mvff_solve_gen(wk->n, mol->h_mat, wk->x_mat, wk->w_u, wk->c_u);
        memcpy(wk->c_d, wk->c_u, n2 * sizeof(double));
        build_chan_density(wk->n, wk->n_up, wk->c_u, 0.0, wk->p_u);
        build_chan_density(wk->n, wk->n_dn, wk->c_d, 0.0, wk->p_d);
    }
}

static void uft_build_both_ops(
    const MvffMol *mol, UftWork *wk, int paired_same)
{
    size_t n2;
    size_t k;
    n2 = (size_t)wk->n * (size_t)wk->n;
    k = 0;
    while (k < n2) {
        wk->p_t[k] = wk->p_u[k] + wk->p_d[k];
        k = k + 1;
    }
    build_chan_op(mol, wk->p_t, wk->p_u, wk->f_u);
    if (paired_same) {
        memcpy(wk->f_d, wk->f_u, n2 * sizeof(double));
    } else {
        build_chan_op(mol, wk->p_t, wk->p_d, wk->f_d);
    }
}

static void uft_diag_update(
    UftWork *wk, int paired_same, double damp)
{
    size_t n2;
    n2 = (size_t)wk->n * (size_t)wk->n;
    mvff_solve_gen(wk->n, wk->f_u, wk->x_mat, wk->w_u, wk->c_u);
    if (paired_same) {
        memcpy(wk->c_d, wk->c_u, n2 * sizeof(double));
        memcpy(wk->w_d, wk->w_u, (size_t)wk->n * sizeof(double));
    } else {
        mvff_solve_gen(wk->n, wk->f_d, wk->x_mat, wk->w_d, wk->c_d);
    }
    build_chan_density(wk->n, wk->n_up, wk->c_u, damp, wk->p_u);
    if (paired_same) {
        memcpy(wk->p_d, wk->p_u, n2 * sizeof(double));
    } else {
        build_chan_density(wk->n, wk->n_dn, wk->c_d, damp, wk->p_d);
    }
}

static double record_dual_diis(
    const MvffMol *mol, const UftWork *wk, int it, int *nh,
    double *fu_h[8], double *fd_h[8],
    double *eu_h[8], double *ed_h[8])
{
    size_t n2;
    int slot;
    double err2;
    n2 = (size_t)wk->n * (size_t)wk->n;
    slot = ((*nh) < 8) ? (*nh) : (it % 8);
    if ((*nh) < 8) {
        *nh = (*nh) + 1;
    }
    memcpy(fu_h[slot], wk->f_u, n2 * sizeof(double));
    memcpy(fd_h[slot], wk->f_d, n2 * sizeof(double));
    err2 = calc_chan_err(wk->n, wk->f_u, wk->p_u, mol->s_mat,
                         eu_h[slot]);
    err2 = err2 + calc_chan_err(wk->n, wk->f_d, wk->p_d, mol->s_mat,
                                ed_h[slot]);
    return sqrt(err2);
}

static double run_uft_static(
    const MvffMol *mol, UftWork *wk, int break_sym,
    int force_paired, int *iters_out)
{
    size_t n2;
    int paired_same;
    double *fu_h[8];
    double *fd_h[8];
    double *eu_h[8];
    double *ed_h[8];
    int nh;
    int it;
    double e_cur;
    double e_old;
    n2 = (size_t)wk->n * (size_t)wk->n;
    paired_same = ((force_paired || !break_sym)
                   && wk->n_up == wk->n_dn) ? 1 : 0;
    uft_init_guess(mol, wk, break_sym, force_paired);
    alloc_dual_diis(n2, fu_h, fd_h, eu_h, ed_h);
    nh = 0;
    e_cur = 0.0;
    e_old = 1e9;
    *iters_out = 0;
    it = 0;
    while (it < 120) {
        double err;
        uft_build_both_ops(mol, wk, paired_same);
        e_cur = eval_uft_stat_energy(mol, wk);
        err = record_dual_diis(mol, wk, it, &nh,
                               fu_h, fd_h, eu_h, ed_h);
        *iters_out = it + 1;
        if (it > 3 && err < 1e-7 && fabs(e_cur - e_old) < 1e-10) {
            it = 120;
        } else {
            e_old = e_cur;
            if (nh >= 2 && it >= 2) {
                apply_dual_diis(n2, nh, fu_h, fd_h, eu_h, ed_h,
                                wk->f_u, wk->f_d);
            }
            uft_diag_update(wk, paired_same, (it < 3) ? 0.35 : 0.0);
        }
        it = it + 1;
    }
    free_dual_diis(fu_h, fd_h, eu_h, ed_h);
    return e_cur;
}

static void quarter_q1(
    const MvffMol *mol, const double *u1, double *q1)
{
    int n;
    size_t n2;
    int p;
    int q;
    int r;
    int s;
    n = mol->nbf;
    n2 = (size_t)n * (size_t)n;
    p = 0;
    while (p < n) {
        q = p;
        while (q < n) {
            const double *row;
            double *qdst;
            row = mol->eri + (size_t)(p * n + q) * n2;
            qdst = q1 + (size_t)(p * n + q) * (size_t)n;
            r = 0;
            while (r < n) {
                double acc;
                const double *rrow;
                acc = 0.0;
                rrow = row + (size_t)r * (size_t)n;
                s = 0;
                while (s < n) {
                    acc = acc + rrow[s] * u1[s];
                    s = s + 1;
                }
                qdst[r] = acc;
                r = r + 1;
            }
            q = q + 1;
        }
        p = p + 1;
    }
}

static void quarter_t1(
    int n, int ns1, int nv1, const double *q1,
    const double *c1, double *t1)
{
    size_t n2;
    int p;
    int q;
    int a;
    int r;
    n2 = (size_t)n * (size_t)n;
    p = 0;
    while (p < n) {
        q = p;
        while (q < n) {
            const double *qsrc;
            qsrc = q1 + (size_t)(p * n + q) * (size_t)n;
            a = 0;
            while (a < nv1) {
                double acc;
                acc = 0.0;
                r = 0;
                while (r < n) {
                    acc = acc + qsrc[r] * c1[r * n + ns1 + a];
                    r = r + 1;
                }
                t1[(size_t)a * n2 + (size_t)(p * n + q)] = acc;
                t1[(size_t)a * n2 + (size_t)(q * n + p)] = acc;
                a = a + 1;
            }
            q = q + 1;
        }
        p = p + 1;
    }
}

static void contract_pair_m(
    int n, int ns2, int nv1, int nv2, const double *t1,
    const double *u2, const double *c2, double *m_mat)
{
    size_t n2;
    double tu2[MVFF_MAX_BF];
    int a;
    int b;
    int k;
    int l;
    n2 = (size_t)n * (size_t)n;
    a = 0;
    while (a < nv1) {
        const double *ta;
        ta = t1 + (size_t)a * n2;
        k = 0;
        while (k < n) {
            double acc;
            acc = 0.0;
            l = 0;
            while (l < n) {
                acc = acc + ta[k * n + l] * u2[l];
                l = l + 1;
            }
            tu2[k] = acc;
            k = k + 1;
        }
        b = 0;
        while (b < nv2) {
            double mab;
            mab = 0.0;
            k = 0;
            while (k < n) {
                mab = mab + tu2[k] * c2[k * n + ns2 + b];
                k = k + 1;
            }
            m_mat[a * nv2 + b] = mab;
            b = b + 1;
        }
        a = a + 1;
    }
}

static double sum_same_chan_fluct(
    int ns, int nv, int o1, int o2,
    const double *w, const double *m_mat)
{
    double ef;
    int a;
    int b;
    ef = 0.0;
    a = 0;
    while (a < nv) {
        double d1;
        d1 = w[ns + a] - w[o1];
        b = a + 1;
        while (b < nv) {
            double d2;
            double diff;
            double den;
            d2 = w[ns + b] - w[o2];
            diff = m_mat[a * nv + b] - m_mat[b * nv + a];
            den = d1 + d2;
            if (den < 0.05) {
                den = 0.05;
            }
            ef = ef - (diff * diff) / den;
            b = b + 1;
        }
        a = a + 1;
    }
    return ef;
}

static double sum_opp_chan_fluct(
    int ns1, int nv1, int o1, const double *w1,
    int ns2, int nv2, int o2, const double *w2,
    const double *m_mat)
{
    double ef;
    int a;
    int b;
    ef = 0.0;
    a = 0;
    while (a < nv1) {
        double d1;
        d1 = w1[ns1 + a] - w1[o1];
        b = 0;
        while (b < nv2) {
            double d2;
            double mab;
            double den;
            d2 = w2[ns2 + b] - w2[o2];
            mab = m_mat[a * nv2 + b];
            den = d1 + d2;
            if (den < 0.05) {
                den = 0.05;
            }
            ef = ef - (mab * mab) / den;
            b = b + 1;
        }
        a = a + 1;
    }
    return ef;
}

typedef struct {
    int sp;
    int ord;
    int ns;
    int nv;
    const double *c_mat;
    const double *w_vec;
} ChanSlice;

static void get_chan_slice(
    const UftWork *wk, int idx, ChanSlice *sl)
{
    if (idx < wk->n_up) {
        sl->sp = 0;
        sl->ord = idx;
        sl->ns = wk->n_up;
        sl->c_mat = wk->c_u;
        sl->w_vec = wk->w_u;
    } else {
        sl->sp = 1;
        sl->ord = idx - wk->n_up;
        sl->ns = wk->n_dn;
        sl->c_mat = wk->c_d;
        sl->w_vec = wk->w_d;
    }
    sl->nv = wk->n - sl->ns;
}

static double eval_pair_fluct(
    const UftWork *wk, int i1, int i2, const double *t1)
{
    ChanSlice s1;
    ChanSlice s2;
    double ef;
    get_chan_slice(wk, i1, &s1);
    get_chan_slice(wk, i2, &s2);
    ef = 0.0;
    if (s1.nv > 0 && s2.nv > 0) {
        double u2[MVFF_MAX_BF];
        double *m_mat;
        int k;
        k = 0;
        while (k < wk->n) {
            u2[k] = s2.c_mat[k * wk->n + s2.ord];
            k = k + 1;
        }
        m_mat = (double *)calloc((size_t)s1.nv * (size_t)s2.nv,
                                 sizeof(double));
        contract_pair_m(wk->n, s2.ns, s1.nv, s2.nv,
                        t1, u2, s2.c_mat, m_mat);
        if (s1.sp == s2.sp) {
            ef = sum_same_chan_fluct(s1.ns, s1.nv, s1.ord, s2.ord,
                                     s1.w_vec, m_mat);
        } else {
            ef = sum_opp_chan_fluct(s1.ns, s1.nv, s1.ord, s1.w_vec,
                                    s2.ns, s2.nv, s2.ord, s2.w_vec,
                                    m_mat);
        }
        free(m_mat);
    }
    return ef;
}

static int is_paired_work(const UftWork *wk) {
    int ok;
    int k;
    int n;
    ok = (wk->n_up == wk->n_dn) ? 1 : 0;
    n = wk->n;
    k = 0;
    while (ok && k < n * n) {
        if (fabs(wk->c_u[k] - wk->c_d[k]) > 1e-12) {
            ok = 0;
        }
        k = k + 1;
    }
    return ok;
}

static double fluct_paired_row(
    const UftWork *wk, int i1, const double *t1)
{
    double ef;
    int i2;
    ef = eval_pair_fluct(wk, i1, wk->n_up + i1, t1);
    i2 = i1 + 1;
    while (i2 < wk->n_up) {
        ef = ef + 2.0 * eval_pair_fluct(wk, i1, i2, t1);
        ef = ef + 2.0 * eval_pair_fluct(wk, i1, wk->n_up + i2, t1);
        i2 = i2 + 1;
    }
    return ef;
}

static double compute_maxwell_fluct(
    const MvffMol *mol, const UftWork *wk)
{
    int n;
    size_t n2;
    int ne;
    int paired;
    int i_lim;
    double *q1;
    double e_fluct;
    int i1;
    n = wk->n;
    n2 = (size_t)n * (size_t)n;
    ne = wk->n_up + wk->n_dn;
    paired = is_paired_work(wk);
    i_lim = paired ? wk->n_up : ne;
    q1 = (double *)calloc((size_t)n * n2, sizeof(double));
    e_fluct = 0.0;
    i1 = 0;
    while (i1 < i_lim) {
        ChanSlice s1;
        get_chan_slice(wk, i1, &s1);
        if (s1.nv > 0) {
            double u1[MVFF_MAX_BF];
            double *t1;
            int k;
            k = 0;
            while (k < n) {
                u1[k] = s1.c_mat[k * n + s1.ord];
                k = k + 1;
            }
            quarter_q1(mol, u1, q1);
            t1 = (double *)calloc((size_t)s1.nv * n2, sizeof(double));
            quarter_t1(n, s1.ns, s1.nv, q1, s1.c_mat, t1);
            if (paired) {
                e_fluct = e_fluct + fluct_paired_row(wk, i1, t1);
            } else {
                int i2;
                i2 = i1 + 1;
                while (i2 < ne) {
                    e_fluct = e_fluct + eval_pair_fluct(wk, i1, i2, t1);
                    i2 = i2 + 1;
                }
            }
            free(t1);
        }
        i1 = i1 + 1;
    }
    free(q1);
    return e_fluct;
}

static void compute_dipole(
    const MvffMol *mol, const UftWork *wk, MvffResult *res)
{
    int n;
    size_t n2;
    double dx;
    double dy;
    double dz;
    int a;
    size_t k;
    n = wk->n;
    n2 = (size_t)n * (size_t)n;
    dx = 0.0;
    dy = 0.0;
    dz = 0.0;
    a = 0;
    while (a < mol->natoms) {
        double zq;
        zq = (double)mol->atoms[a].z_nuc;
        dx = dx + zq * mol->atoms[a].x;
        dy = dy + zq * mol->atoms[a].y;
        dz = dz + zq * mol->atoms[a].z;
        a = a + 1;
    }
    k = 0;
    while (k < n2) {
        double pt;
        pt = wk->p_u[k] + wk->p_d[k];
        dx = dx - pt * mol->dx_mat[k];
        dy = dy - pt * mol->dy_mat[k];
        dz = dz - pt * mol->dz_mat[k];
        k = k + 1;
    }
    res->dip[0] = dx * MVFF_DEBYE_PER_AU;
    res->dip[1] = dy * MVFF_DEBYE_PER_AU;
    res->dip[2] = dz * MVFF_DEBYE_PER_AU;
    res->dip_mag = sqrt(dx * dx + dy * dy + dz * dz)
                   * MVFF_DEBYE_PER_AU;
}

static void copy_sheaths_out(
    int n, int ns, const double *c_col, double *c_row_out)
{
    int i;
    int k;
    if (c_row_out != NULL) {
        i = 0;
        while (i < ns) {
            k = 0;
            while (k < n) {
                c_row_out[i * n + k] = c_col[k * n + i];
                k = k + 1;
            }
            i = i + 1;
        }
    }
}

static void solve_uft_single(
    const MvffMol *mol, int n_up, int n_dn,
    int break_sym, int force_paired,
    MvffResult *res, double *c_up_out, double *c_dn_out)
{
    UftWork wk;
    int iters;
    double e_stat;
    double e_fluct;
    alloc_uft_work(&wk, mol->nbf, n_up, n_dn);
    e_stat = run_uft_static(mol, &wk, break_sym, force_paired,
                            &iters);
    e_fluct = compute_maxwell_fluct(mol, &wk);
    res->e_stat = e_stat;
    res->e_fluct = e_fluct;
    res->e_tot = e_stat + e_fluct;
    res->iters = iters;
    compute_dipole(mol, &wk, res);
    copy_sheaths_out(mol->nbf, n_up, wk.c_u, c_up_out);
    copy_sheaths_out(mol->nbf, n_dn, wk.c_d, c_dn_out);
    free_uft_work(&wk);
}

void mvff_solve_uft(
    const MvffMol *mol, int n_up, int n_dn,
    int break_sym, int force_paired,
    MvffResult *res, double *c_up_out, double *c_dn_out)
{
    if (break_sym && !force_paired && n_up == n_dn
        && mol->natoms >= 2) {
        MvffResult r_pair;
        MvffResult r_brk;
        double *cu_p;
        double *cd_p;
        double *cu_b;
        double *cd_b;
        size_t sz;
        sz = (size_t)n_up * (size_t)mol->nbf;
        cu_p = (double *)calloc(sz + 1, sizeof(double));
        cd_p = (double *)calloc(sz + 1, sizeof(double));
        cu_b = (double *)calloc(sz + 1, sizeof(double));
        cd_b = (double *)calloc(sz + 1, sizeof(double));
        solve_uft_single(mol, n_up, n_dn, 0, 1, &r_pair, cu_p, cd_p);
        solve_uft_single(mol, n_up, n_dn, 1, 0, &r_brk, cu_b, cd_b);
        if (r_brk.e_stat < r_pair.e_stat - 1e-6) {
            *res = r_brk;
            if (c_up_out != NULL) {
                memcpy(c_up_out, cu_b, sz * sizeof(double));
            }
            if (c_dn_out != NULL) {
                memcpy(c_dn_out, cd_b, sz * sizeof(double));
            }
        } else {
            *res = r_pair;
            if (c_up_out != NULL) {
                memcpy(c_up_out, cu_p, sz * sizeof(double));
            }
            if (c_dn_out != NULL) {
                memcpy(c_dn_out, cd_p, sz * sizeof(double));
            }
        }
        free(cu_p);
        free(cd_p);
        free(cu_b);
        free(cd_b);
    } else {
        solve_uft_single(mol, n_up, n_dn, break_sym, force_paired,
                         res, c_up_out, c_dn_out);
    }
}

static void build_ud_overlap(
    const MvffMol *mol, int n_up, int n_dn,
    const double *c_up, const double *c_dn, double *ov)
{
    int n;
    double *sc_d;
    int i;
    int j;
    int k;
    int l;
    n = mol->nbf;
    sc_d = (double *)calloc((size_t)n_dn * (size_t)n + 1,
                            sizeof(double));
    i = 0;
    while (i < n_dn) {
        k = 0;
        while (k < n) {
            double s;
            s = 0.0;
            l = 0;
            while (l < n) {
                s = s + mol->s_mat[k * n + l] * c_dn[i * n + l];
                l = l + 1;
            }
            sc_d[i * n + k] = s;
            k = k + 1;
        }
        i = i + 1;
    }
    i = 0;
    while (i < n_up) {
        j = 0;
        while (j < n_dn) {
            double s;
            s = 0.0;
            k = 0;
            while (k < n) {
                s = s + c_up[i * n + k] * sc_d[j * n + k];
                k = k + 1;
            }
            ov[i * n_dn + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    free(sc_d);
}

void mvff_extract_unpaired(
    const MvffMol *mol, int n_up, int n_dn,
    const double *c_up, const double *c_dn,
    double *u_a, double *u_b)
{
    int n;
    double *ov;
    double *m_mat;
    double *w;
    double *v;
    int i;
    int j;
    int k;
    n = mol->nbf;
    ov = (double *)calloc((size_t)n_up * (size_t)n_dn + 1,
                          sizeof(double));
    m_mat = (double *)calloc((size_t)n_up * (size_t)n_up + 1,
                             sizeof(double));
    w = (double *)calloc((size_t)n_up + 1, sizeof(double));
    v = (double *)calloc((size_t)n_up * (size_t)n_up + 1,
                         sizeof(double));
    build_ud_overlap(mol, n_up, n_dn, c_up, c_dn, ov);
    i = 0;
    while (i < n_up) {
        j = 0;
        while (j < n_up) {
            double s;
            s = 0.0;
            k = 0;
            while (k < n_dn) {
                s = s + ov[i * n_dn + k] * ov[j * n_dn + k];
                k = k + 1;
            }
            m_mat[i * n_up + j] = s;
            j = j + 1;
        }
        i = i + 1;
    }
    mvff_jacobi(n_up, m_mat, w, v);
    k = 0;
    while (k < n) {
        double sa;
        double sb;
        sa = 0.0;
        sb = 0.0;
        i = 0;
        while (i < n_up) {
            sa = sa + v[i * n_up + 0] * c_up[i * n + k];
            sb = sb + v[i * n_up + 1] * c_up[i * n + k];
            i = i + 1;
        }
        u_a[k] = sa;
        u_b[k] = sb;
        k = k + 1;
    }
    free(ov);
    free(m_mat);
    free(w);
    free(v);
}

static double shift_eri_axis(
    const MvffBasis *ba, const MvffBasis *bb,
    const MvffBasis *bc, const MvffBasis *bd,
    int axis, double h)
{
    double cc[3];
    double cd[3];
    double acc;
    int p;
    int q;
    int r;
    int s;
    cc[0] = bc->ctr[0];
    cc[1] = bc->ctr[1];
    cc[2] = bc->ctr[2];
    cd[0] = bd->ctr[0];
    cd[1] = bd->ctr[1];
    cd[2] = bd->ctr[2];
    cc[axis] = cc[axis] + h;
    cd[axis] = cd[axis] + h;
    acc = 0.0;
    p = 0;
    while (p < ba->nprim) {
        q = 0;
        while (q < bb->nprim) {
            double c1;
            c1 = ba->coef[p] * bb->coef[q];
            r = 0;
            while (r < bc->nprim) {
                s = 0;
                while (s < bd->nprim) {
                    double c2;
                    c2 = c1 * bc->coef[r] * bd->coef[s];
                    acc = acc + c2 * mvff_eri_prim(
                        ba->expn[p], ba->ctr, ba->ang,
                        bb->expn[q], bb->ctr, bb->ang,
                        bc->expn[r], cc, bc->ang,
                        bd->expn[s], cd, bd->ang);
                    s = s + 1;
                }
                r = r + 1;
            }
            q = q + 1;
        }
        p = p + 1;
    }
    return acc;
}

static double dipolar_zz_bf(
    const MvffBasis *ba, const MvffBasis *bb,
    const MvffBasis *bc, const MvffBasis *bd)
{
    double h;
    double e0;
    double fx;
    double fy;
    double fz;
    double res;
    h = 1.0e-3;
    e0 = shift_eri_axis(ba, bb, bc, bd, 0, 0.0);
    fx = (shift_eri_axis(ba, bb, bc, bd, 0, h)
          + shift_eri_axis(ba, bb, bc, bd, 0, -h) - 2.0 * e0)
         / (h * h);
    fy = (shift_eri_axis(ba, bb, bc, bd, 1, h)
          + shift_eri_axis(ba, bb, bc, bd, 1, -h) - 2.0 * e0)
         / (h * h);
    fz = (shift_eri_axis(ba, bb, bc, bd, 2, h)
          + shift_eri_axis(ba, bb, bc, bd, 2, -h) - 2.0 * e0)
         / (h * h);
    res = (fx + fy - 2.0 * fz) / 3.0;
    return res;
}

static int collect_active_bf(
    int n, const double *u_a, const double *u_b, int *act)
{
    int na;
    int m;
    na = 0;
    m = 0;
    while (m < n) {
        if (fabs(u_a[m]) >= 1e-6 || fabs(u_b[m]) >= 1e-6) {
            act[na] = m;
            na = na + 1;
        }
        m = m + 1;
    }
    return na;
}

static double pair_sym_prod(
    int i, int j, const double *u1, const double *u2)
{
    double val;
    if (i == j) {
        val = u1[i] * u2[j];
    } else {
        val = u1[i] * u2[j] + u1[j] * u2[i];
    }
    return val;
}

static double sum_dss_kl(
    const MvffMol *mol, int na, const int *act,
    const double *u_a, const double *u_b,
    int bi, int bj, double paa_ij, double pab_ij)
{
    double acc;
    int pk;
    int pl;
    acc = 0.0;
    pk = 0;
    while (pk < na) {
        int bk;
        bk = act[pk];
        pl = pk;
        while (pl < na) {
            int bl;
            double wt;
            bl = act[pl];
            wt = paa_ij * pair_sym_prod(bk, bl, u_b, u_b)
                 - pab_ij * pair_sym_prod(bk, bl, u_a, u_b);
            if (fabs(wt) >= 1e-8) {
                acc = acc + wt * dipolar_zz_bf(
                    &mol->bf[bi], &mol->bf[bj],
                    &mol->bf[bk], &mol->bf[bl]);
            }
            pl = pl + 1;
        }
        pk = pk + 1;
    }
    return acc;
}

double mvff_o2_magnetic_dss(
    const MvffMol *mol, const double *u_a, const double *u_b)
{
    int act[MVFF_MAX_BF];
    int na;
    double i_zz;
    int pi;
    int pj;
    double alpha;
    double d_au;
    na = collect_active_bf(mol->nbf, u_a, u_b, act);
    i_zz = 0.0;
    pi = 0;
    while (pi < na) {
        int bi;
        bi = act[pi];
        pj = pi;
        while (pj < na) {
            int bj;
            double paa_ij;
            double pab_ij;
            bj = act[pj];
            paa_ij = pair_sym_prod(bi, bj, u_a, u_a);
            pab_ij = pair_sym_prod(bi, bj, u_a, u_b);
            if (fabs(paa_ij) >= 1e-8 || fabs(pab_ij) >= 1e-8) {
                i_zz = i_zz + sum_dss_kl(mol, na, act, u_a, u_b,
                                         bi, bj, paa_ij, pab_ij);
            }
            pj = pj + 1;
        }
        pi = pi + 1;
    }
    alpha = 1.0 / MVFF_C_AU;
    d_au = (3.0 / 16.0) * MVFF_GE * MVFF_GE * alpha * alpha * i_zz;
    return d_au * MVFF_HA_TO_CM1;
}

void mvff_compute_maxent(
    int n_states, const double *energies, double temp_k,
    MvffMaxEnt *out)
{
    double beta;
    double e0;
    double z_s;
    double e1;
    double e2;
    double ent;
    int k;
    out->temp_k = temp_k;
    out->n_states = n_states;
    beta = 1.0 / (MVFF_KB_AU * temp_k);
    e0 = energies[0];
    k = 1;
    while (k < n_states) {
        if (energies[k] < e0) {
            e0 = energies[k];
        }
        k = k + 1;
    }
    z_s = 0.0;
    k = 0;
    while (k < n_states) {
        z_s = z_s + exp(-beta * (energies[k] - e0));
        k = k + 1;
    }
    e1 = 0.0;
    e2 = 0.0;
    ent = 0.0;
    k = 0;
    while (k < n_states) {
        double pk;
        double de;
        de = energies[k] - e0;
        pk = exp(-beta * de) / z_s;
        e1 = e1 + pk * de;
        e2 = e2 + pk * de * de;
        if (pk > 1e-300) {
            ent = ent - pk * log(pk);
        }
        k = k + 1;
    }
    out->z_part = z_s;
    out->e_avg = e0 + e1;
    out->f_helm = e0 - (1.0 / beta) * log(z_s);
    out->s_ent = MVFF_KB_AU * ent;
    out->c_v = (e2 - e1 * e1) * beta * beta * MVFF_KB_AU;
}
