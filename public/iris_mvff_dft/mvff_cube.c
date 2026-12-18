#include "mvff_types.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    double pa[3];
    double pb[3];
    double inv2g;
    double weight;
    int la[3];
    int lb[3];
    int ltot;
    int grp_idx;
} CubePair;

typedef struct {
    double g;
    double p[3];
    int max_ltot;
    int start;
    int count;
} CubeGroup;

typedef struct {
    double pa[3];
    double pb[3];
    double pc[3];
    double inv2g;
    const double *fm;
} CubeVrrCtx;

typedef struct {
    double orig[3];
    double step;
    int n[3];
} CubeBox;

typedef struct {
    CubePair *pairs;
    CubeGroup *groups;
    int npairs;
    int ngroups;
} CubeTable;

static int first_pos_ax(const int l[3]) {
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

static double cube_vrr(
    const CubeVrrCtx *c, const int la[3], const int lb[3], int m)
{
    int d;
    int l1[3];
    int l2[3];
    int lb1[3];
    double res;
    d = first_pos_ax(la);
    if (d >= 0) {
        memcpy(l1, la, sizeof(l1));
        l1[d] = l1[d] - 1;
        res = c->pa[d] * cube_vrr(c, l1, lb, m)
              - c->pc[d] * cube_vrr(c, l1, lb, m + 1);
        if (l1[d] > 0) {
            memcpy(l2, l1, sizeof(l2));
            l2[d] = l2[d] - 1;
            res = res + l1[d] * c->inv2g
                  * (cube_vrr(c, l2, lb, m)
                     - cube_vrr(c, l2, lb, m + 1));
        }
        if (lb[d] > 0) {
            memcpy(lb1, lb, sizeof(lb1));
            lb1[d] = lb1[d] - 1;
            res = res + lb[d] * c->inv2g
                  * (cube_vrr(c, l1, lb1, m)
                     - cube_vrr(c, l1, lb1, m + 1));
        }
    } else {
        d = first_pos_ax(lb);
        if (d >= 0) {
            memcpy(l1, lb, sizeof(l1));
            l1[d] = l1[d] - 1;
            res = c->pb[d] * cube_vrr(c, la, l1, m)
                  - c->pc[d] * cube_vrr(c, la, l1, m + 1);
            if (l1[d] > 0) {
                memcpy(l2, l1, sizeof(l2));
                l2[d] = l2[d] - 1;
                res = res + l1[d] * c->inv2g
                      * (cube_vrr(c, la, l2, m)
                         - cube_vrr(c, la, l2, m + 1));
            }
        } else {
            res = c->fm[m];
        }
    }
    return res;
}

static double eval_pair_vrr(
    const CubePair *pr, const double pc[3],
    const double *fm, int m)
{
    double val;
    if (pr->ltot == 0) {
        val = fm[m];
    } else if (pr->ltot == 1) {
        int d;
        d = first_pos_ax(pr->la);
        if (d >= 0) {
            val = pr->pa[d] * fm[m] - pc[d] * fm[m + 1];
        } else {
            d = first_pos_ax(pr->lb);
            val = pr->pb[d] * fm[m] - pc[d] * fm[m + 1];
        }
    } else {
        CubeVrrCtx ctx;
        memcpy(ctx.pa, pr->pa, sizeof(ctx.pa));
        memcpy(ctx.pb, pr->pb, sizeof(ctx.pb));
        memcpy(ctx.pc, pc, sizeof(ctx.pc));
        ctx.inv2g = pr->inv2g;
        ctx.fm = fm;
        val = cube_vrr(&ctx, pr->la, pr->lb, m);
    }
    return val;
}

static void accum_pair_efield(
    const CubePair *pr, double g, const double pc[3],
    const double *fm, double e_el[3])
{
    double v1;
    double w;
    int d;
    w = pr->weight;
    if (pr->ltot == 0) {
        double fac;
        fac = 2.0 * g * w * fm[1];
        e_el[0] = e_el[0] + fac * pc[0];
        e_el[1] = e_el[1] + fac * pc[1];
        e_el[2] = e_el[2] + fac * pc[2];
    } else {
        CubeVrrCtx ctx;
        memcpy(ctx.pa, pr->pa, sizeof(ctx.pa));
        memcpy(ctx.pb, pr->pb, sizeof(ctx.pb));
        memcpy(ctx.pc, pc, sizeof(ctx.pc));
        ctx.inv2g = pr->inv2g;
        ctx.fm = fm;
        v1 = eval_pair_vrr(pr, pc, fm, 1);
        d = 0;
        while (d < 3) {
            double dv;
            dv = 2.0 * g * pc[d] * v1;
            if (pr->la[d] > 0) {
                int lm[3];
                memcpy(lm, pr->la, sizeof(lm));
                lm[d] = lm[d] - 1;
                dv = dv + (double)pr->la[d]
                     * cube_vrr(&ctx, lm, pr->lb, 1);
            }
            if (pr->lb[d] > 0) {
                int lm[3];
                memcpy(lm, pr->lb, sizeof(lm));
                lm[d] = lm[d] - 1;
                dv = dv + (double)pr->lb[d]
                     * cube_vrr(&ctx, pr->la, lm, 1);
            }
            e_el[d] = e_el[d] + w * dv;
            d = d + 1;
        }
    }
}

static void build_total_density(
    int nbf, int n_up, int n_dn,
    const double *c_up, const double *c_dn, double *p_tot)
{
    int mu;
    int nu;
    int i;
    mu = 0;
    while (mu < nbf) {
        nu = 0;
        while (nu < nbf) {
            double s;
            s = 0.0;
            i = 0;
            while (i < n_up) {
                s = s + c_up[i * nbf + mu] * c_up[i * nbf + nu];
                i = i + 1;
            }
            i = 0;
            while (i < n_dn) {
                s = s + c_dn[i * nbf + mu] * c_dn[i * nbf + nu];
                i = i + 1;
            }
            p_tot[mu * nbf + nu] = s;
            nu = nu + 1;
        }
        mu = mu + 1;
    }
}

static int find_or_add_group(
    CubeGroup *groups, int *ng,
    double g, const double p[3], int ltot)
{
    int idx;
    int found;
    found = -1;
    idx = 0;
    while (idx < *ng && found < 0) {
        double dg;
        double dx;
        double dy;
        double dz;
        dg = fabs(groups[idx].g - g);
        dx = fabs(groups[idx].p[0] - p[0]);
        dy = fabs(groups[idx].p[1] - p[1]);
        dz = fabs(groups[idx].p[2] - p[2]);
        if (dg < 1e-11 && dx < 1e-11 && dy < 1e-11 && dz < 1e-11) {
            found = idx;
        }
        idx = idx + 1;
    }
    if (found < 0) {
        found = *ng;
        groups[found].g = g;
        groups[found].p[0] = p[0];
        groups[found].p[1] = p[1];
        groups[found].p[2] = p[2];
        groups[found].max_ltot = ltot;
        groups[found].start = 0;
        groups[found].count = 0;
        *ng = (*ng) + 1;
    } else if (ltot > groups[found].max_ltot) {
        groups[found].max_ltot = ltot;
    }
    return found;
}

static void reorder_pairs_by_group(
    CubeTable *tab, const CubePair *raw)
{
    int g;
    int i;
    int pos;
    int *cursor;
    cursor = (int *)calloc((size_t)(tab->ngroups + 1), sizeof(int));
    i = 0;
    while (i < tab->npairs) {
        g = raw[i].grp_idx;
        tab->groups[g].count = tab->groups[g].count + 1;
        i = i + 1;
    }
    pos = 0;
    g = 0;
    while (g < tab->ngroups) {
        tab->groups[g].start = pos;
        cursor[g] = pos;
        pos = pos + tab->groups[g].count;
        g = g + 1;
    }
    i = 0;
    while (i < tab->npairs) {
        int dst;
        g = raw[i].grp_idx;
        dst = cursor[g];
        tab->pairs[dst] = raw[i];
        cursor[g] = dst + 1;
        i = i + 1;
    }
    free(cursor);
}

static int count_max_prim_pairs(const MvffMol *mol) {
    int nprim_tot;
    int mu;
    nprim_tot = 0;
    mu = 0;
    while (mu < mol->nbf) {
        nprim_tot = nprim_tot + mol->bf[mu].nprim;
        mu = mu + 1;
    }
    return nprim_tot * (nprim_tot + 1) / 2 + 1;
}

static void add_bf_pair_prims(
    const MvffBasis *ba, const MvffBasis *bb, double p_wt,
    CubePair *raw, int *np, CubeGroup *groups, int *ng)
{
    int ia;
    int ib;
    int d;
    double d2;
    d2 = 0.0;
    d = 0;
    while (d < 3) {
        double df;
        df = ba->ctr[d] - bb->ctr[d];
        d2 = d2 + df * df;
        d = d + 1;
    }
    ia = 0;
    while (ia < ba->nprim) {
        ib = 0;
        while (ib < bb->nprim) {
            double a;
            double b;
            double g;
            double w;
            a = ba->expn[ia];
            b = bb->expn[ib];
            g = a + b;
            w = p_wt * ba->coef[ia] * bb->coef[ib]
                * (2.0 * MVFF_PI / g) * exp(-a * b * d2 / g);
            if (fabs(w) >= 1e-12) {
                double p[3];
                int ltot;
                CubePair *pr;
                pr = &raw[*np];
                d = 0;
                while (d < 3) {
                    p[d] = (a * ba->ctr[d] + b * bb->ctr[d]) / g;
                    pr->pa[d] = p[d] - ba->ctr[d];
                    pr->pb[d] = p[d] - bb->ctr[d];
                    pr->la[d] = ba->ang[d];
                    pr->lb[d] = bb->ang[d];
                    d = d + 1;
                }
                ltot = ba->ang[0] + ba->ang[1] + ba->ang[2]
                       + bb->ang[0] + bb->ang[1] + bb->ang[2];
                pr->inv2g = 0.5 / g;
                pr->weight = w;
                pr->ltot = ltot;
                pr->grp_idx = find_or_add_group(groups, ng, g,
                                                p, ltot);
                *np = (*np) + 1;
            }
            ib = ib + 1;
        }
        ia = ia + 1;
    }
}

static void build_cube_table(
    const MvffMol *mol, const double *p_tot, CubeTable *tab)
{
    int cap;
    CubePair *raw;
    int mu;
    int nu;
    cap = count_max_prim_pairs(mol);
    raw = (CubePair *)malloc((size_t)cap * sizeof(CubePair));
    tab->pairs = (CubePair *)malloc((size_t)cap * sizeof(CubePair));
    tab->groups = (CubeGroup *)malloc((size_t)cap
                                      * sizeof(CubeGroup));
    tab->npairs = 0;
    tab->ngroups = 0;
    mu = 0;
    while (mu < mol->nbf) {
        nu = mu;
        while (nu < mol->nbf) {
            double p_wt;
            p_wt = p_tot[mu * mol->nbf + nu];
            if (mu != nu) {
                p_wt = 2.0 * p_wt;
            }
            if (fabs(p_wt) >= 1e-12) {
                add_bf_pair_prims(&mol->bf[mu], &mol->bf[nu], p_wt,
                                  raw, &tab->npairs,
                                  tab->groups, &tab->ngroups);
            }
            nu = nu + 1;
        }
        mu = mu + 1;
    }
    reorder_pairs_by_group(tab, raw);
    free(raw);
}

static void free_cube_table(CubeTable *tab) {
    free(tab->pairs);
    free(tab->groups);
    tab->pairs = NULL;
    tab->groups = NULL;
    tab->npairs = 0;
    tab->ngroups = 0;
}

static void compute_cube_box(
    const MvffMol *mol, double step_bohr, double pad_bohr,
    CubeBox *box)
{
    double lo[3];
    double hi[3];
    int a;
    int d;
    lo[0] = mol->atoms[0].x;
    lo[1] = mol->atoms[0].y;
    lo[2] = mol->atoms[0].z;
    hi[0] = lo[0];
    hi[1] = lo[1];
    hi[2] = lo[2];
    a = 1;
    while (a < mol->natoms) {
        double c[3];
        c[0] = mol->atoms[a].x;
        c[1] = mol->atoms[a].y;
        c[2] = mol->atoms[a].z;
        d = 0;
        while (d < 3) {
            if (c[d] < lo[d]) {
                lo[d] = c[d];
            }
            if (c[d] > hi[d]) {
                hi[d] = c[d];
            }
            d = d + 1;
        }
        a = a + 1;
    }
    box->step = step_bohr;
    d = 0;
    while (d < 3) {
        double span;
        double mid;
        span = (hi[d] - lo[d]) + 2.0 * pad_bohr;
        box->n[d] = (int)ceil(span / step_bohr) + 1;
        if (box->n[d] < 2) {
            box->n[d] = 2;
        }
        mid = 0.5 * (lo[d] + hi[d]);
        box->orig[d] = mid - 0.5 * (double)(box->n[d] - 1)
                             * step_bohr;
        d = d + 1;
    }
}

static void write_cube_header(
    FILE *fp, const char *title, double e_tot,
    const MvffMol *mol, const CubeBox *box)
{
    int a;
    fprintf(fp, "%s\n", title);
    fprintf(fp, "Pure UFT (D F = J) + MaxEnt  E_UFT = %.8f Ha\n",
            e_tot);
    fprintf(fp, "%5d %12.6f %12.6f %12.6f\n",
            mol->natoms, box->orig[0], box->orig[1], box->orig[2]);
    fprintf(fp, "%5d %12.6f %12.6f %12.6f\n",
            box->n[0], box->step, 0.0, 0.0);
    fprintf(fp, "%5d %12.6f %12.6f %12.6f\n",
            box->n[1], 0.0, box->step, 0.0);
    fprintf(fp, "%5d %12.6f %12.6f %12.6f\n",
            box->n[2], 0.0, 0.0, box->step);
    a = 0;
    while (a < mol->natoms) {
        fprintf(fp, "%5d %12.6f %12.6f %12.6f %12.6f\n",
                mol->atoms[a].z_nuc, (double)mol->atoms[a].z_nuc,
                mol->atoms[a].x, mol->atoms[a].y, mol->atoms[a].z);
        a = a + 1;
    }
}

static void eval_ao_pt(
    const MvffMol *mol, double px, double py, double pz,
    double *ao)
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
        ao[mu] = ang * rad;
        mu = mu + 1;
    }
}

static double eval_density_pt(
    const MvffMol *mol, int n_up, int n_dn,
    const double *c_up, const double *c_dn,
    double px, double py, double pz)
{
    double ao[MVFF_MAX_BF];
    double rho;
    int i;
    int mu;
    int nbf;
    nbf = mol->nbf;
    eval_ao_pt(mol, px, py, pz, ao);
    rho = 0.0;
    i = 0;
    while (i < n_up) {
        double v;
        v = 0.0;
        mu = 0;
        while (mu < nbf) {
            v = v + c_up[i * nbf + mu] * ao[mu];
            mu = mu + 1;
        }
        rho = rho + v * v;
        i = i + 1;
    }
    i = 0;
    while (i < n_dn) {
        double v;
        v = 0.0;
        mu = 0;
        while (mu < nbf) {
            v = v + c_dn[i * nbf + mu] * ao[mu];
            mu = mu + 1;
        }
        rho = rho + v * v;
        i = i + 1;
    }
    return rho;
}

static void eval_esp_ef_pt(
    const MvffMol *mol, const CubeTable *tab,
    const double r[3], int need_ef,
    double *esp_out, double *ef_out)
{
    double v_nuc;
    double v_el;
    double e_nuc[3];
    double e_el[3];
    int a;
    int g_idx;
    v_nuc = 0.0;
    v_el = 0.0;
    e_nuc[0] = 0.0;
    e_nuc[1] = 0.0;
    e_nuc[2] = 0.0;
    e_el[0] = 0.0;
    e_el[1] = 0.0;
    e_el[2] = 0.0;
    a = 0;
    while (a < mol->natoms) {
        double dr[3];
        double r_dist;
        double z;
        dr[0] = r[0] - mol->atoms[a].x;
        dr[1] = r[1] - mol->atoms[a].y;
        dr[2] = r[2] - mol->atoms[a].z;
        r_dist = sqrt(dr[0] * dr[0] + dr[1] * dr[1] + dr[2] * dr[2]);
        if (r_dist < 1e-4) {
            r_dist = 1e-4;
        }
        z = (double)mol->atoms[a].z_nuc;
        v_nuc = v_nuc + z / r_dist;
        if (need_ef) {
            double inv_r3;
            inv_r3 = z / (r_dist * r_dist * r_dist);
            e_nuc[0] = e_nuc[0] + dr[0] * inv_r3;
            e_nuc[1] = e_nuc[1] + dr[1] * inv_r3;
            e_nuc[2] = e_nuc[2] + dr[2] * inv_r3;
        }
        a = a + 1;
    }
    g_idx = 0;
    while (g_idx < tab->ngroups) {
        const CubeGroup *grp;
        double pc[3];
        double pc2;
        double fm[9];
        int m_max;
        int k;
        int end_k;
        grp = &tab->groups[g_idx];
        pc[0] = grp->p[0] - r[0];
        pc[1] = grp->p[1] - r[1];
        pc[2] = grp->p[2] - r[2];
        pc2 = pc[0] * pc[0] + pc[1] * pc[1] + pc[2] * pc[2];
        m_max = grp->max_ltot + (need_ef ? 1 : 0);
        mvff_boys_table(m_max, grp->g * pc2, fm);
        k = grp->start;
        end_k = k + grp->count;
        while (k < end_k) {
            const CubePair *pr;
            pr = &tab->pairs[k];
            v_el = v_el + pr->weight * eval_pair_vrr(pr, pc, fm, 0);
            if (need_ef) {
                accum_pair_efield(pr, grp->g, pc, fm, e_el);
            }
            k = k + 1;
        }
        g_idx = g_idx + 1;
    }
    *esp_out = v_nuc - v_el;
    if (need_ef) {
        double ex;
        double ey;
        double ez;
        ex = e_nuc[0] + e_el[0];
        ey = e_nuc[1] + e_el[1];
        ez = e_nuc[2] + e_el[2];
        *ef_out = sqrt(ex * ex + ey * ey + ez * ez);
    }
}

static void write_cube_val(FILE *fp, double val, int iz, int nz) {
    fprintf(fp, " %12.5E", val);
    if ((iz + 1) % 6 == 0 || iz == nz - 1) {
        fprintf(fp, "\n");
    }
}

static int export_density_cube(
    const char *path, const MvffMol *mol, int n_up, int n_dn,
    const double *c_up, const double *c_dn, double e_tot,
    const CubeBox *box)
{
    FILE *fp;
    int ok;
    ok = 0;
    fp = fopen(path, "w");
    if (fp == NULL) {
        printf("Error: could not write cube file '%s'\n", path);
    } else {
        int ix;
        int iy;
        int iz;
        double sum_rho;
        double dv;
        write_cube_header(
            fp, "Iris MV-FF Electron Charge Density (a.u.)",
            e_tot, mol, box);
        sum_rho = 0.0;
        ix = 0;
        while (ix < box->n[0]) {
            double rx;
            rx = box->orig[0] + (double)ix * box->step;
            iy = 0;
            while (iy < box->n[1]) {
                double ry;
                ry = box->orig[1] + (double)iy * box->step;
                iz = 0;
                while (iz < box->n[2]) {
                    double rz;
                    double rho;
                    rz = box->orig[2] + (double)iz * box->step;
                    rho = eval_density_pt(mol, n_up, n_dn,
                                          c_up, c_dn, rx, ry, rz);
                    sum_rho = sum_rho + rho;
                    write_cube_val(fp, rho, iz, box->n[2]);
                    iz = iz + 1;
                }
                iy = iy + 1;
            }
            ix = ix + 1;
        }
        fclose(fp);
        dv = box->step * box->step * box->step;
        printf("  Wrote electron density cube to %s "
               "(%dx%dx%d, int rho dV = %.4f e)\n",
               path, box->n[0], box->n[1], box->n[2],
               sum_rho * dv);
        ok = 1;
    }
    return ok;
}

static int export_esp_ef_cubes(
    const char *esp_path, const char *ef_path,
    const MvffMol *mol, const CubeTable *tab,
    double e_tot, const CubeBox *box)
{
    FILE *fp_esp;
    FILE *fp_ef;
    int ok;
    int need_ef;
    fp_esp = (esp_path != NULL) ? fopen(esp_path, "w") : NULL;
    fp_ef = (ef_path != NULL) ? fopen(ef_path, "w") : NULL;
    ok = 1;
    if (esp_path != NULL && fp_esp == NULL) {
        printf("Error: could not write cube file '%s'\n", esp_path);
        ok = 0;
    }
    if (ef_path != NULL && fp_ef == NULL) {
        printf("Error: could not write cube file '%s'\n", ef_path);
        ok = 0;
    }
    if (ok) {
        int ix;
        int iy;
        int iz;
        double esp_min;
        double esp_max;
        need_ef = (fp_ef != NULL) ? 1 : 0;
        if (fp_esp != NULL) {
            write_cube_header(
                fp_esp,
                "Iris MV-FF Electrostatic Potential (a.u.)",
                e_tot, mol, box);
        }
        if (fp_ef != NULL) {
            write_cube_header(
                fp_ef,
                "Iris MV-FF Electric Field Magnitude (a.u.)",
                e_tot, mol, box);
        }
        esp_min = 1e30;
        esp_max = -1e30;
        ix = 0;
        while (ix < box->n[0]) {
            double r[3];
            r[0] = box->orig[0] + (double)ix * box->step;
            iy = 0;
            while (iy < box->n[1]) {
                r[1] = box->orig[1] + (double)iy * box->step;
                iz = 0;
                while (iz < box->n[2]) {
                    double esp_v;
                    double ef_v;
                    r[2] = box->orig[2] + (double)iz * box->step;
                    ef_v = 0.0;
                    eval_esp_ef_pt(mol, tab, r, need_ef,
                                   &esp_v, &ef_v);
                    if (esp_v < esp_min) {
                        esp_min = esp_v;
                    }
                    if (esp_v > esp_max) {
                        esp_max = esp_v;
                    }
                    if (fp_esp != NULL) {
                        write_cube_val(fp_esp, esp_v, iz, box->n[2]);
                    }
                    if (fp_ef != NULL) {
                        write_cube_val(fp_ef, ef_v, iz, box->n[2]);
                    }
                    iz = iz + 1;
                }
                iy = iy + 1;
            }
            ix = ix + 1;
        }
        if (fp_esp != NULL) {
            printf("  Wrote electrostatic potential cube to %s "
                   "(%dx%dx%d, min=%.4f max=%.4f Ha/e)\n",
                   esp_path, box->n[0], box->n[1], box->n[2],
                   esp_min, esp_max);
        }
        if (fp_ef != NULL) {
            printf("  Wrote electric field magnitude cube to %s "
                   "(%dx%dx%d)\n",
                   ef_path, box->n[0], box->n[1], box->n[2]);
        }
    }
    if (fp_esp != NULL) {
        fclose(fp_esp);
    }
    if (fp_ef != NULL) {
        fclose(fp_ef);
    }
    return ok;
}

int mvff_write_cubes(
    const MvffMol *mol, int n_up, int n_dn,
    const double *c_up, const double *c_dn, double e_tot,
    double step_bohr, double pad_bohr,
    const char *dens_path, const char *esp_path,
    const char *efield_path)
{
    CubeBox box;
    int ok;
    ok = 1;
    compute_cube_box(mol, step_bohr, pad_bohr, &box);
    if (dens_path != NULL) {
        if (!export_density_cube(dens_path, mol, n_up, n_dn,
                                 c_up, c_dn, e_tot, &box)) {
            ok = 0;
        }
    }
    if (ok && (esp_path != NULL || efield_path != NULL)) {
        double *p_tot;
        CubeTable tab;
        p_tot = (double *)calloc(
            (size_t)mol->nbf * (size_t)mol->nbf, sizeof(double));
        build_total_density(mol->nbf, n_up, n_dn, c_up, c_dn, p_tot);
        build_cube_table(mol, p_tot, &tab);
        if (!export_esp_ef_cubes(esp_path, efield_path, mol, &tab,
                                 e_tot, &box)) {
            ok = 0;
        }
        free_cube_table(&tab);
        free(p_tot);
    }
    return ok;
}
