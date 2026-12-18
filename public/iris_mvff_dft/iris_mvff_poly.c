/*
 * iris_mvff_poly.c
 *
 * Polyatomic CLI and Benchmark Suite for the Iris Pure Unified Field
 * Theory (D F = J) + Jaynesian MaxEnt Multivector Field Functional
 * (MV-FF).
 *
 * Usage:
 *   ./iris_mvff_poly --benchmark
 *   ./iris_mvff_poly <file.xyz> [--unpaired <k>] [--paired]
 *                    [--diffuse] [--forces] [--opt]
 *                    [--opt-steps <n>] [--show-coord]
 *                    [--opt-out <out.xyz>] [--maxent <T_K>]
 *                    [--cube-dens <f>] [--cube-esp <f>]
 *                    [--cube-efield <f>] [--cube-step <a0>]
 *                    [--cube-pad <a0>]
 */

#include "mvff_types.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int eq_nocase(const char *a, const char *b) {
    int i;
    int same;
    i = 0;
    same = 1;
    while (same && (a[i] != '\0' || b[i] != '\0')) {
        int ca;
        int cb;
        ca = tolower((unsigned char)a[i]);
        cb = tolower((unsigned char)b[i]);
        if (ca != cb) {
            same = 0;
        }
        i = i + 1;
    }
    return same;
}

static int elem_to_z(const char *sym) {
    static const char *names[8] = {
        "H", "He", "Li", "C", "N", "O", "F", "Ne"
    };
    static const int zvals[8] = {1, 2, 3, 6, 7, 8, 9, 10};
    int i;
    int z;
    z = 0;
    i = 0;
    while (i < 8 && z == 0) {
        if (eq_nocase(sym, names[i])) {
            z = zvals[i];
        }
        i = i + 1;
    }
    if (z == 0 && isdigit((unsigned char)sym[0])) {
        int num;
        num = atoi(sym);
        i = 0;
        while (i < 8 && z == 0) {
            if (num == zvals[i]) {
                z = num;
            }
            i = i + 1;
        }
    }
    return z;
}

static const char *z_to_elem(int z) {
    static const char *names[8] = {
        "H", "He", "Li", "C", "N", "O", "F", "Ne"
    };
    static const int zvals[8] = {1, 2, 3, 6, 7, 8, 9, 10};
    const char *res;
    int i;
    res = "?";
    i = 0;
    while (i < 8) {
        if (zvals[i] == z) {
            res = names[i];
        }
        i = i + 1;
    }
    return res;
}

static void skip_rest_of_line(FILE *fp) {
    int ch;
    ch = fgetc(fp);
    while (ch != '\n' && ch != EOF) {
        ch = fgetc(fp);
    }
}

static int read_xyz_file(const char *path, MvffMol *mol) {
    FILE *fp;
    int ok;
    int nat;
    int i;
    ok = 0;
    memset(mol, 0, sizeof(*mol));
    fp = fopen(path, "r");
    if (fp == NULL) {
        printf("Error: could not open XYZ file '%s'\n", path);
    } else {
        if (fscanf(fp, "%d", &nat) == 1 && nat > 0
            && nat <= MVFF_MAX_ATOMS) {
            skip_rest_of_line(fp);
            skip_rest_of_line(fp);
            mol->natoms = nat;
            ok = 1;
            i = 0;
            while (i < nat && ok) {
                char sym[16];
                double ax;
                double ay;
                double az;
                if (fscanf(fp, "%15s %lf %lf %lf",
                           sym, &ax, &ay, &az) == 4) {
                    mol->atoms[i].z_nuc = elem_to_z(sym);
                    mol->atoms[i].x = ax * MVFF_BOHR_PER_ANG;
                    mol->atoms[i].y = ay * MVFF_BOHR_PER_ANG;
                    mol->atoms[i].z = az * MVFF_BOHR_PER_ANG;
                    if (mol->atoms[i].z_nuc == 0) {
                        printf("Error: unsupported element '%s' "
                               "(supported: H,He,Li,C,N,O,F,Ne)\n",
                               sym);
                        ok = 0;
                    }
                } else {
                    printf("Error: malformed atom line %d in '%s'\n",
                           i + 1, path);
                    ok = 0;
                }
                i = i + 1;
            }
        } else {
            printf("Error: invalid atom count in '%s' (1..%d)\n",
                   path, MVFF_MAX_ATOMS);
        }
        fclose(fp);
    }
    return ok;
}

static int total_electrons(const MvffMol *mol) {
    int ne;
    int i;
    ne = 0;
    i = 0;
    while (i < mol->natoms) {
        ne = ne + mol->atoms[i].z_nuc;
        i = i + 1;
    }
    return ne;
}

static double eval_mol_uft_energy(
    const MvffMol *base, int n_up, int n_dn, int add_diff,
    int break_sym, int force_paired, MvffResult *res_out)
{
    MvffMol m;
    MvffResult r;
    memset(&m, 0, sizeof(m));
    m.natoms = base->natoms;
    memcpy(m.atoms, base->atoms,
           (size_t)base->natoms * sizeof(MvffAtom));
    mvff_init_mol(&m, add_diff, NULL);
    mvff_solve_uft(&m, n_up, n_dn, break_sym, force_paired,
                   &r, NULL, NULL);
    mvff_free_mol(&m);
    if (res_out != NULL) {
        *res_out = r;
    }
    return r.e_tot;
}

static int find_heaviest_atom(const MvffMol *mol) {
    int best;
    int best_z;
    int a;
    best = 0;
    best_z = -1;
    a = 0;
    while (a < mol->natoms) {
        if (mol->atoms[a].z_nuc > best_z) {
            best_z = mol->atoms[a].z_nuc;
            best = a;
        }
        a = a + 1;
    }
    return best;
}

static void eval_atom_force(
    const MvffMol *base, const double *q_base, MvffMol *work,
    int atom_a, int n_up, int n_dn, int force_paired,
    double f_out[3])
{
    double h;
    int d;
    h = 5.0e-3;
    d = 0;
    while (d < 3) {
        MvffResult rp;
        MvffResult rm;
        mvff_update_atom_shift(base, q_base, atom_a, d, h, work);
        mvff_solve_uft(work, n_up, n_dn, 0, force_paired,
                       &rp, NULL, NULL);
        mvff_update_atom_shift(base, q_base, atom_a, d, -h, work);
        mvff_solve_uft(work, n_up, n_dn, 0, force_paired,
                       &rm, NULL, NULL);
        f_out[d] = -(rp.e_tot - rm.e_tot) / (2.0 * h);
        d = d + 1;
    }
}

static double compute_uft_forces(
    const MvffMol *mol, int n_up, int n_dn, int add_diff,
    int force_paired, double forces[MVFF_MAX_ATOMS][3])
{
    double max_f;
    int a;
    int d;
    max_f = 0.0;
    a = 0;
    while (a < mol->natoms) {
        forces[a][0] = 0.0;
        forces[a][1] = 0.0;
        forces[a][2] = 0.0;
        a = a + 1;
    }
    if (mol->natoms >= 2) {
        MvffMol base;
        MvffMol work;
        double *q_base;
        int skip_a;
        double sum_f[3];
        memset(&base, 0, sizeof(base));
        base.natoms = mol->natoms;
        memcpy(base.atoms, mol->atoms,
               (size_t)mol->natoms * sizeof(MvffAtom));
        mvff_init_mol(&base, add_diff, NULL);
        mvff_alloc_mol_clone(&base, &work);
        q_base = (double *)calloc(
            (size_t)base.nbf * (size_t)base.nbf, sizeof(double));
        mvff_compute_qscr(&base, q_base);
        skip_a = find_heaviest_atom(&base);
        sum_f[0] = 0.0;
        sum_f[1] = 0.0;
        sum_f[2] = 0.0;
        a = 0;
        while (a < base.natoms) {
            if (a != skip_a) {
                eval_atom_force(&base, q_base, &work, a, n_up, n_dn,
                                force_paired, forces[a]);
                sum_f[0] = sum_f[0] + forces[a][0];
                sum_f[1] = sum_f[1] + forces[a][1];
                sum_f[2] = sum_f[2] + forces[a][2];
            }
            a = a + 1;
        }
        forces[skip_a][0] = -sum_f[0];
        forces[skip_a][1] = -sum_f[1];
        forces[skip_a][2] = -sum_f[2];
        a = 0;
        while (a < base.natoms) {
            d = 0;
            while (d < 3) {
                if (fabs(forces[a][d]) > max_f) {
                    max_f = fabs(forces[a][d]);
                }
                d = d + 1;
            }
            a = a + 1;
        }
        free(q_base);
        mvff_free_mol(&work);
        mvff_free_mol(&base);
    }
    return max_f;
}

static void apply_force_step(
    const MvffMol *src, double forces[MVFF_MAX_ATOMS][3],
    double sc, MvffMol *dst)
{
    int a;
    *dst = *src;
    a = 0;
    while (a < src->natoms) {
        dst->atoms[a].x = dst->atoms[a].x + sc * forces[a][0];
        dst->atoms[a].y = dst->atoms[a].y + sc * forces[a][1];
        dst->atoms[a].z = dst->atoms[a].z + sc * forces[a][2];
        a = a + 1;
    }
}

static double calc_bb_step(
    int nat, double dx[MVFF_MAX_ATOMS][3],
    double f_new[MVFF_MAX_ATOMS][3],
    double f_old[MVFF_MAX_ATOMS][3], double fallback)
{
    double num;
    double den;
    int a;
    int d;
    double step;
    num = 0.0;
    den = 0.0;
    a = 0;
    while (a < nat) {
        d = 0;
        while (d < 3) {
            double dg;
            dg = f_old[a][d] - f_new[a][d];
            num = num + dx[a][d] * dg;
            den = den + dg * dg;
            d = d + 1;
        }
        a = a + 1;
    }
    step = fallback;
    if (den > 1e-12 && num > 1e-12) {
        step = num / den;
        if (step < 0.2) {
            step = 0.2;
        }
        if (step > 5.0) {
            step = 5.0;
        }
    }
    return step;
}

static void record_step_dx(
    int nat, double forces[MVFF_MAX_ATOMS][3], double sc,
    double dx[MVFF_MAX_ATOMS][3], double f_prev[MVFF_MAX_ATOMS][3])
{
    int a;
    int d;
    a = 0;
    while (a < nat) {
        d = 0;
        while (d < 3) {
            dx[a][d] = sc * forces[a][d];
            f_prev[a][d] = forces[a][d];
            d = d + 1;
        }
        a = a + 1;
    }
}

static int line_search_step(
    const MvffMol *mol, double forces[MVFF_MAX_ATOMS][3],
    int n_up, int n_dn, int add_diff, int force_paired,
    double e_cur, double sc_init,
    MvffMol *best_mol, double *e_out, double *sc_out)
{
    double sc;
    int ls;
    int ok;
    sc = sc_init;
    ls = 0;
    ok = 0;
    while (ls < 5 && !ok) {
        MvffMol trial;
        double e_try;
        apply_force_step(mol, forces, sc, &trial);
        e_try = eval_mol_uft_energy(&trial, n_up, n_dn, add_diff,
                                    0, force_paired, NULL);
        if (e_try < e_cur) {
            *best_mol = trial;
            *e_out = e_try;
            *sc_out = sc;
            ok = 1;
        } else {
            sc = 0.4 * sc;
        }
        ls = ls + 1;
    }
    return ok;
}

static int optimize_geometry(
    MvffMol *mol, int n_up, int n_dn, int add_diff,
    int force_paired, int max_steps, int verbose)
{
    double forces[MVFF_MAX_ATOMS][3];
    double f_prev[MVFF_MAX_ATOMS][3];
    double dx[MVFF_MAX_ATOMS][3];
    double step;
    double e_cur;
    double max_f;
    int has_prev;
    int conv;
    int it;
    step = 1.0;
    has_prev = 0;
    conv = 0;
    max_f = 0.0;
    e_cur = eval_mol_uft_energy(mol, n_up, n_dn, add_diff,
                                0, force_paired, NULL);
    it = 0;
    while (it < max_steps && !conv) {
        max_f = compute_uft_forces(mol, n_up, n_dn, add_diff,
                                   force_paired, forces);
        if (verbose) {
            printf("  opt step %2d: E_UFT = %.8f Ha  "
                   "max|F| = %.5f Ha/a0\n", it, e_cur, max_f);
        }
        if (max_f < 1.5e-3) {
            conv = 1;
        } else {
            MvffMol next_mol;
            double e_next;
            double sc_used;
            double sc;
            if (has_prev) {
                step = calc_bb_step(mol->natoms, dx, forces,
                                    f_prev, step);
            }
            sc = step;
            if (sc * max_f > 0.12) {
                sc = 0.12 / max_f;
            }
            if (line_search_step(mol, forces, n_up, n_dn, add_diff,
                                 force_paired, e_cur, sc,
                                 &next_mol, &e_next, &sc_used)) {
                record_step_dx(mol->natoms, forces, sc_used,
                               dx, f_prev);
                *mol = next_mol;
                e_cur = e_next;
                step = sc_used;
                has_prev = 1;
            } else {
                conv = 1;
            }
        }
        it = it + 1;
    }
    if (verbose) {
        if (max_f < 1.5e-3) {
            printf("  opt converged in %d step(s) "
                   "(max|F| = %.5f Ha/a0)\n", it - 1, max_f);
        } else {
            printf("  opt stopped after %d step(s) "
                   "(max|F| = %.5f Ha/a0)\n", it, max_f);
        }
    }
    return (max_f < 1.5e-3) ? 1 : 0;
}

static double eval_atom_uft(int z_nuc, int n_up, int n_dn) {
    MvffMol m;
    MvffResult r;
    memset(&m, 0, sizeof(m));
    m.natoms = 1;
    m.atoms[0].z_nuc = z_nuc;
    mvff_init_mol(&m, 0, NULL);
    mvff_solve_uft(&m, n_up, n_dn, 0, 0, &r, NULL, NULL);
    mvff_free_mol(&m);
    return r.e_tot;
}

static void bench_n2_triple(void) {
    static const double rs[5] = {2.074, 2.500, 3.200, 5.000, 7.000};
    double e_2n;
    int i;
    e_2n = 2.0 * eval_atom_uft(7, 5, 2);
    printf("\n=== 1. N2 Triple-Bond Stretch (6-31G*, Pure UFT) ===\n");
    printf("2 * N(5,2): E_UFT = %.6f Ha\n", e_2n);
    printf("  R(a0)      E_UFT(Ha)   dE_UFT(kcal)  dE_RHF   dE_LDA\n");
    i = 0;
    while (i < 5) {
        MvffMol m;
        MvffGrid g;
        MvffResult r;
        double e_rhf;
        double e_lda;
        memset(&m, 0, sizeof(m));
        m.natoms = 2;
        m.atoms[0].z_nuc = 7;
        m.atoms[0].z = -0.5 * rs[i];
        m.atoms[1].z_nuc = 7;
        m.atoms[1].z = 0.5 * rs[i];
        mvff_init_mol(&m, 0, NULL);
        mvff_init_grid(&m, &g);
        mvff_solve_uft(&m, 7, 7, 1, 0, &r, NULL, NULL);
        e_rhf = mvff_run_rhf(&m, 7, NULL, NULL);
        e_lda = mvff_run_rks_lda(&m, &g, 7);
        printf("%7.3f  %12.6f  %12.2f  %+7.2f  %+7.2f\n",
               rs[i], r.e_tot,
               (r.e_tot - e_2n) * MVFF_HA_TO_KCAL,
               (e_rhf - e_2n) * MVFF_HA_TO_KCAL,
               (e_lda - e_2n) * MVFF_HA_TO_KCAL);
        mvff_free_grid(&g);
        mvff_free_mol(&m);
        i = i + 1;
    }
}

static void make_h2o(MvffMol *m, double roh, double deg) {
    double th;
    memset(m, 0, sizeof(*m));
    th = deg * MVFF_PI / 180.0;
    m->natoms = 3;
    m->atoms[0].z_nuc = 8;
    m->atoms[1].z_nuc = 1;
    m->atoms[1].x = roh * sin(0.5 * th);
    m->atoms[1].z = roh * cos(0.5 * th);
    m->atoms[2].z_nuc = 1;
    m->atoms[2].x = -roh * sin(0.5 * th);
    m->atoms[2].z = roh * cos(0.5 * th);
}

static void bench_h2o_maxent(double r_eq, double ang_eq) {
    static const double temps[3] = {298.15, 500.0, 1000.0};
    double e_grid[11];
    int k;
    int ti;
    printf("\n--- H2O Discrete Jaynesian MaxEnt Bending States ---\n");
    k = 0;
    while (k < 11) {
        MvffMol m;
        double deg;
        deg = ang_eq - 25.0 + 5.0 * (double)k;
        make_h2o(&m, r_eq, deg);
        e_grid[k] = eval_mol_uft_energy(&m, 5, 5, 0, 0, 1, NULL);
        k = k + 1;
    }
    printf("   T(K)        Z_MaxEnt   <dE>(kcal)  S(cal/molK)"
           "  Cv(cal/molK)\n");
    ti = 0;
    while (ti < 3) {
        MvffMaxEnt me;
        double e_min;
        mvff_compute_maxent(11, e_grid, temps[ti], &me);
        e_min = e_grid[5];
        printf("%8.2f  %12.5f  %10.4f  %11.4f  %12.4f\n",
               me.temp_k, me.z_part,
               (me.e_avg - e_min) * MVFF_HA_TO_KCAL,
               me.s_ent * MVFF_HA_TO_KCAL * 1000.0,
               me.c_v * MVFF_HA_TO_KCAL * 1000.0);
        ti = ti + 1;
    }
}

static void bench_h2o_suite(void) {
    static const double rs[5] = {1.8089, 2.600, 3.500, 4.500, 6.000};
    double e_at;
    MvffMol m_opt;
    double r1;
    double dx1;
    double dz1;
    double dx2;
    double dz2;
    double ang_opt;
    int i;
    e_at = eval_atom_uft(8, 5, 3) + 2.0 * eval_atom_uft(1, 1, 0);
    printf("\n=== 2. H2O Opt, Stretch & MaxEnt (6-31G**) ===\n");
    printf("O(5,3) + 2 H: E_UFT = %.6f Ha\n", e_at);
    make_h2o(&m_opt, 1.90, 96.0);
    optimize_geometry(&m_opt, 5, 5, 0, 1, 16, 0);
    dx1 = m_opt.atoms[1].x - m_opt.atoms[0].x;
    dz1 = m_opt.atoms[1].z - m_opt.atoms[0].z;
    dx2 = m_opt.atoms[2].x - m_opt.atoms[0].x;
    dz2 = m_opt.atoms[2].z - m_opt.atoms[0].z;
    r1 = sqrt(dx1 * dx1 + dz1 * dz1);
    ang_opt = acos((dx1 * dx2 + dz1 * dz2) / (r1 * r1))
              * 180.0 / MVFF_PI;
    printf("Opt H2O (from 1.90 a0, 96 deg): R_OH = %.4f a0, "
           "theta = %.2f deg\n", r1, ang_opt);
    printf(" R_OH(a0)    E_UFT(Ha)   dE_UFT(kcal)  Dip(D)  dE_RHF"
           "  dE_LDA\n");
    i = 0;
    while (i < 5) {
        MvffMol m;
        MvffGrid g;
        MvffResult r;
        double e_rhf;
        double e_lda;
        make_h2o(&m, rs[i], 104.5);
        mvff_init_mol(&m, 0, NULL);
        mvff_init_grid(&m, &g);
        mvff_solve_uft(&m, 5, 5, 1, 0, &r, NULL, NULL);
        e_rhf = mvff_run_rhf(&m, 5, NULL, NULL);
        e_lda = mvff_run_rks_lda(&m, &g, 5);
        printf("%8.4f  %12.6f  %12.2f  %6.3f  %+7.2f  %+7.2f\n",
               rs[i], r.e_tot,
               (r.e_tot - e_at) * MVFF_HA_TO_KCAL, r.dip_mag,
               (e_rhf - e_at) * MVFF_HA_TO_KCAL,
               (e_lda - e_at) * MVFF_HA_TO_KCAL);
        mvff_free_grid(&g);
        mvff_free_mol(&m);
        i = i + 1;
    }
    bench_h2o_maxent(r1, ang_opt);
}

static void bench_o2_magnetic(void) {
    MvffMol m;
    MvffResult r_par;
    MvffResult r_cld;
    double *cu;
    double *cd;
    double *ua;
    double *ub;
    double dss;
    printf("\n=== 3. O2 Paramagnetism & D_SS (6-31G*) ===\n");
    memset(&m, 0, sizeof(m));
    m.natoms = 2;
    m.atoms[0].z_nuc = 8;
    m.atoms[0].z = -1.141;
    m.atoms[1].z_nuc = 8;
    m.atoms[1].z = 1.141;
    mvff_init_mol(&m, 0, NULL);
    cu = (double *)calloc((size_t)(9 * m.nbf), sizeof(double));
    cd = (double *)calloc((size_t)(7 * m.nbf), sizeof(double));
    ua = (double *)calloc((size_t)m.nbf, sizeof(double));
    ub = (double *)calloc((size_t)m.nbf, sizeof(double));
    mvff_solve_uft(&m, 9, 7, 0, 0, &r_par, cu, cd);
    mvff_solve_uft(&m, 8, 8, 0, 1, &r_cld, NULL, NULL);
    mvff_extract_unpaired(&m, 9, 7, cu, cd, ua, ub);
    dss = mvff_o2_magnetic_dss(&m, ua, ub);
    printf("O2 parallel (9+, 7-): E_stat = %.6f  E_UFT = %.6f Ha\n",
           r_par.e_stat, r_par.e_tot);
    printf("O2 paired   (8+, 8-): E_stat = %.6f  E_UFT = %.6f Ha\n",
           r_cld.e_stat, r_cld.e_tot);
    printf("Splitting (paired - parallel) = %+.2f kcal/mol\n",
           (r_cld.e_tot - r_par.e_tot) * MVFF_HA_TO_KCAL);
    printf("3D Biot-Savart magnetic dipolar D_SS = %+.4f cm^-1\n", dss);
    free(cu);
    free(cd);
    free(ua);
    free(ub);
    mvff_free_mol(&m);
}

static void bench_ch4_atom(void) {
    MvffMol m;
    MvffResult r;
    double e_at;
    double a;
    printf("\n=== 4. CH4 Tetrahedral Atomization (6-31G**) ===\n");
    e_at = eval_atom_uft(6, 4, 2) + 4.0 * eval_atom_uft(1, 1, 0);
    memset(&m, 0, sizeof(m));
    a = 2.054 / sqrt(3.0);
    m.natoms = 5;
    m.atoms[0].z_nuc = 6;
    m.atoms[1].z_nuc = 1;
    m.atoms[1].x = a;
    m.atoms[1].y = a;
    m.atoms[1].z = a;
    m.atoms[2].z_nuc = 1;
    m.atoms[2].x = a;
    m.atoms[2].y = -a;
    m.atoms[2].z = -a;
    m.atoms[3].z_nuc = 1;
    m.atoms[3].x = -a;
    m.atoms[3].y = a;
    m.atoms[3].z = -a;
    m.atoms[4].z_nuc = 1;
    m.atoms[4].x = -a;
    m.atoms[4].y = -a;
    m.atoms[4].z = a;
    mvff_init_mol(&m, 0, NULL);
    mvff_solve_uft(&m, 5, 5, 0, 1, &r, NULL, NULL);
    printf("CH4 eq: E_UFT = %.6f Ha  dE_atom = %.2f kcal/mol  "
           "Dip = %.4f D\n",
           r.e_tot, (r.e_tot - e_at) * MVFF_HA_TO_KCAL, r.dip_mag);
    mvff_free_mol(&m);
}

static void build_water_dimer(MvffMol *dim, double r_oo) {
    double roh;
    double th;
    int a;
    roh = 1.8089;
    th = 104.5 * MVFF_PI / 180.0;
    memset(dim, 0, sizeof(*dim));
    dim->natoms = 6;
    dim->atoms[0].z_nuc = 8;
    dim->atoms[1].z_nuc = 1;
    dim->atoms[1].z = roh;
    dim->atoms[2].z_nuc = 1;
    dim->atoms[2].x = roh * sin(th);
    dim->atoms[2].z = roh * cos(th);
    dim->atoms[3].z_nuc = 8;
    dim->atoms[3].z = r_oo;
    dim->atoms[4].z_nuc = 1;
    dim->atoms[4].x = -0.58 * roh;
    dim->atoms[4].y = 0.81 * roh;
    dim->atoms[4].z = r_oo + 0.61 * roh;
    dim->atoms[5].z_nuc = 1;
    dim->atoms[5].x = -0.58 * roh;
    dim->atoms[5].y = -0.81 * roh;
    dim->atoms[5].z = r_oo + 0.61 * roh;
    a = 4;
    while (a <= 5) {
        double dx;
        double dy;
        double dz;
        double r0;
        dx = dim->atoms[a].x - dim->atoms[3].x;
        dy = dim->atoms[a].y - dim->atoms[3].y;
        dz = dim->atoms[a].z - dim->atoms[3].z;
        r0 = sqrt(dx * dx + dy * dy + dz * dz);
        dim->atoms[a].x = dim->atoms[3].x + dx * roh / r0;
        dim->atoms[a].y = dim->atoms[3].y + dy * roh / r0;
        dim->atoms[a].z = dim->atoms[3].z + dz * roh / r0;
        a = a + 1;
    }
}

static void bench_water_dimer(void) {
    static const double r_oo[5] = {5.00, 5.50, 6.00, 7.00, 10.00};
    static const int gh_a[6] = {0, 0, 0, 1, 1, 1};
    static const int gh_b[6] = {1, 1, 1, 0, 0, 0};
    int i;
    printf("\n=== 5. (H2O)2 Counterpoise H-Bond (6-31+G**) ===\n");
    printf(" R_OO(a0)  dE_stat(kcal)  dE_fluct(kcal)  dE_UFT(kcal)\n");
    i = 0;
    while (i < 5) {
        MvffMol dm;
        MvffMol ma;
        MvffMol mb;
        MvffResult rd;
        MvffResult ra;
        MvffResult rb;
        build_water_dimer(&dm, r_oo[i]);
        ma = dm;
        mb = dm;
        mvff_init_mol(&dm, 1, NULL);
        mvff_init_mol(&ma, 1, gh_a);
        mvff_init_mol(&mb, 1, gh_b);
        mvff_solve_uft(&dm, 10, 10, 0, 1, &rd, NULL, NULL);
        mvff_solve_uft(&ma, 5, 5, 0, 1, &ra, NULL, NULL);
        mvff_solve_uft(&mb, 5, 5, 0, 1, &rb, NULL, NULL);
        printf("%8.2f  %+13.2f  %+14.2f  %+12.2f\n",
               r_oo[i],
               (rd.e_stat - ra.e_stat - rb.e_stat) * MVFF_HA_TO_KCAL,
               (rd.e_fluct - ra.e_fluct - rb.e_fluct)
               * MVFF_HA_TO_KCAL,
               (rd.e_tot - ra.e_tot - rb.e_tot) * MVFF_HA_TO_KCAL);
        mvff_free_mol(&dm);
        mvff_free_mol(&ma);
        mvff_free_mol(&mb);
        i = i + 1;
    }
}

typedef struct {
    const char *xyz_path;
    const char *opt_out;
    const char *cube_dens;
    const char *cube_esp;
    const char *cube_efield;
    int benchmark;
    int show_help;
    int unpaired;
    int paired;
    int diff;
    int forces;
    int opt;
    int opt_steps;
    int show_coord;
    double maxent_t;
    double cube_step;
    double cube_pad;
    int bad_arg;
} CliOpts;

static void print_usage(const char *prog) {
    printf("Usage:\n");
    printf("  %s --benchmark\n", prog);
    printf("  %s <file.xyz> [options]\n", prog);
    printf("Options (may appear before or after <file.xyz>):\n");
    printf("  --unpaired <k>      excess parallel-helicity sheaths\n");
    printf("  --paired            enforce equal spatial channels\n");
    printf("  --diffuse           use 6-31+G(d,p) diffuse shells\n");
    printf("  --forces            print Cartesian nuclear forces\n");
    printf("  --opt               optimize Cartesian geometry\n");
    printf("  --opt-steps <n>     max opt steps (default 20)\n");
    printf("  --show-coord        print new .xyz file block\n");
    printf("  --opt-out <file>    write optimized geometry (.xyz)\n");
    printf("  --maxent <T_K>      MaxEnt thermodynamics at T (K)\n");
    printf("  --cube-dens <file>  write electron density (.cube)\n");
    printf("  --cube-esp <file>   write electrostat. pot. (.cube)\n");
    printf("  --cube-efield <f>   write |E| field cube (.cube)\n");
    printf("  --cube-step <a0>    cube spacing in Bohr (def 0.25)\n");
    printf("  --cube-pad <a0>     cube padding in Bohr (def 4.0)\n");
    printf("  --help, -h          show this message\n");
}

static void print_opt_geometry(const MvffMol *mol) {
    int a;
    int b;
    printf("  Optimized geometry (Angstrom):\n");
    a = 0;
    while (a < mol->natoms) {
        printf("    %-2s  %11.6f  %11.6f  %11.6f\n",
               z_to_elem(mol->atoms[a].z_nuc),
               mol->atoms[a].x / MVFF_BOHR_PER_ANG,
               mol->atoms[a].y / MVFF_BOHR_PER_ANG,
               mol->atoms[a].z / MVFF_BOHR_PER_ANG);
        a = a + 1;
    }
    printf("  Interatomic distances (< 2.0 A):\n");
    a = 0;
    while (a < mol->natoms) {
        b = a + 1;
        while (b < mol->natoms) {
            double dx;
            double dy;
            double dz;
            double r_ang;
            dx = mol->atoms[a].x - mol->atoms[b].x;
            dy = mol->atoms[a].y - mol->atoms[b].y;
            dz = mol->atoms[a].z - mol->atoms[b].z;
            r_ang = sqrt(dx * dx + dy * dy + dz * dz)
                    / MVFF_BOHR_PER_ANG;
            if (r_ang < 2.0) {
                printf("    %s(%d)-%s(%d) = %.4f A (%.4f a0)\n",
                       z_to_elem(mol->atoms[a].z_nuc), a,
                       z_to_elem(mol->atoms[b].z_nuc), b,
                       r_ang, r_ang * MVFF_BOHR_PER_ANG);
            }
            b = b + 1;
        }
        a = a + 1;
    }
}

static void write_xyz_stream(
    FILE *fp, const MvffMol *mol, double e_tot)
{
    int a;
    fprintf(fp, "%d\n", mol->natoms);
    fprintf(fp, "Iris MV-FF E_UFT = %.8f Ha\n", e_tot);
    a = 0;
    while (a < mol->natoms) {
        fprintf(fp, "%-2s  %12.6f  %12.6f  %12.6f\n",
                z_to_elem(mol->atoms[a].z_nuc),
                mol->atoms[a].x / MVFF_BOHR_PER_ANG,
                mol->atoms[a].y / MVFF_BOHR_PER_ANG,
                mol->atoms[a].z / MVFF_BOHR_PER_ANG);
        a = a + 1;
    }
}

static void write_xyz_file(
    const char *path, const MvffMol *mol, double e_tot)
{
    FILE *fp;
    fp = fopen(path, "w");
    if (fp == NULL) {
        printf("Error: could not write XYZ file '%s'\n", path);
    } else {
        write_xyz_stream(fp, mol, e_tot);
        fclose(fp);
        printf("  Wrote optimized geometry to %s\n", path);
    }
}

static void print_cli_forces(
    const MvffMol *mol, int n_up, int n_dn,
    int add_diff, int force_paired)
{
    double forces[MVFF_MAX_ATOMS][3];
    double mf;
    int a;
    mf = compute_uft_forces(mol, n_up, n_dn, add_diff,
                            force_paired, forces);
    printf("  Nuclear forces (Ha/a0, max=%.5f):\n", mf);
    a = 0;
    while (a < mol->natoms) {
        printf("    atom %d (Z=%d): %+10.6f %+10.6f %+10.6f\n",
               a, mol->atoms[a].z_nuc,
               forces[a][0], forces[a][1], forces[a][2]);
        a = a + 1;
    }
}

static void print_cli_maxent(
    const MvffMol *mol, int n_up, int n_dn,
    int add_diff, int force_paired, double maxent_t)
{
    double e_lv[7];
    MvffMaxEnt me;
    int k;
    k = 0;
    while (k < 7) {
        MvffMol mt;
        double sc;
        int a;
        mt = *mol;
        sc = 1.0 + 0.03 * (double)(k - 3);
        a = 0;
        while (a < mt.natoms) {
            mt.atoms[a].x = mt.atoms[a].x * sc;
            mt.atoms[a].y = mt.atoms[a].y * sc;
            mt.atoms[a].z = mt.atoms[a].z * sc;
            a = a + 1;
        }
        e_lv[k] = eval_mol_uft_energy(&mt, n_up, n_dn, add_diff,
                                      0, force_paired, NULL);
        k = k + 1;
    }
    mvff_compute_maxent(7, e_lv, maxent_t, &me);
    printf("  MaxEnt (T=%.2f K): Z=%.5f  <E>=%.6f Ha  "
           "S=%.4f cal/molK  Cv=%.4f cal/molK\n",
           me.temp_k, me.z_part, me.e_avg,
           me.s_ent * MVFF_HA_TO_KCAL * 1000.0,
           me.c_v * MVFF_HA_TO_KCAL * 1000.0);
}

static int solve_final_and_cubes(
    const MvffMol *mol_in, int n_up, int n_dn,
    const CliOpts *o, MvffResult *res_out)
{
    MvffMol m;
    int want_cube;
    int ok;
    double *cu;
    double *cd;
    ok = 1;
    want_cube = (o->cube_dens != NULL || o->cube_esp != NULL
                 || o->cube_efield != NULL) ? 1 : 0;
    memset(&m, 0, sizeof(m));
    m.natoms = mol_in->natoms;
    memcpy(m.atoms, mol_in->atoms,
           (size_t)mol_in->natoms * sizeof(MvffAtom));
    mvff_init_mol(&m, o->diff, NULL);
    cu = NULL;
    cd = NULL;
    if (want_cube) {
        cu = (double *)calloc(
            (size_t)n_up * (size_t)m.nbf + 1, sizeof(double));
        cd = (double *)calloc(
            (size_t)n_dn * (size_t)m.nbf + 1, sizeof(double));
    }
    mvff_solve_uft(&m, n_up, n_dn, (o->paired == 0) ? 1 : 0,
                   o->paired, res_out, cu, cd);
    if (want_cube) {
        ok = mvff_write_cubes(&m, n_up, n_dn, cu, cd, res_out->e_tot,
                              o->cube_step, o->cube_pad,
                              o->cube_dens, o->cube_esp,
                              o->cube_efield);
        free(cu);
        free(cd);
    }
    mvff_free_mol(&m);
    return ok;
}

static int run_cli_xyz(const CliOpts *o) {
    MvffMol mol;
    int rc;
    rc = 1;
    if (read_xyz_file(o->xyz_path, &mol)) {
        int nbf;
        nbf = mvff_count_bf(&mol, o->diff);
        if (nbf <= 0 || nbf > MVFF_MAX_BF) {
            printf("Error: molecule requires %d basis functions "
                   "(max %d)\n", nbf, MVFF_MAX_BF);
        } else {
            int ne;
            int n_up;
            int n_dn;
            int cube_ok;
            MvffResult res;
            ne = total_electrons(&mol);
            n_up = (ne + o->unpaired) / 2;
            n_dn = ne - n_up;
            printf("XYZ: %s  (natoms=%d, nbf=%d, N_+=%d, N_-=%d)\n",
                   o->xyz_path, mol.natoms, nbf, n_up, n_dn);
            if (o->opt) {
                optimize_geometry(&mol, n_up, n_dn, o->diff,
                                  o->paired, o->opt_steps, 1);
            }
            cube_ok = solve_final_and_cubes(&mol, n_up, n_dn,
                                            o, &res);
            printf("  E_stat  = %.8f Ha\n", res.e_stat);
            printf("  E_fluct = %.8f Ha\n", res.e_fluct);
            printf("  E_UFT   = %.8f Ha\n", res.e_tot);
            printf("  Dipole  = %.4f D  (%.4f, %.4f, %.4f)\n",
                   res.dip_mag, res.dip[0], res.dip[1], res.dip[2]);
            if (o->opt) {
                print_opt_geometry(&mol);
                if (o->opt_out != NULL) {
                    write_xyz_file(o->opt_out, &mol, res.e_tot);
                }
            }
            if (o->show_coord) {
                printf("--- XYZ ---\n");
                write_xyz_stream(stdout, &mol, res.e_tot);
                printf("--- END XYZ ---\n");
            }
            if (o->forces) {
                print_cli_forces(&mol, n_up, n_dn, o->diff, o->paired);
            }
            if (o->maxent_t > 0.0 && mol.natoms >= 2) {
                print_cli_maxent(&mol, n_up, n_dn, o->diff,
                                 o->paired, o->maxent_t);
            }
            rc = cube_ok ? 0 : 1;
        }
    }
    return rc;
}

static int parse_cube_opt(
    int argc, char **argv, int i, CliOpts *o)
{
    int adv;
    adv = 0;
    if (strcmp(argv[i], "--cube-dens") == 0 && i + 1 < argc) {
        o->cube_dens = argv[i + 1];
        adv = 2;
    } else if (strcmp(argv[i], "--cube-esp") == 0 && i + 1 < argc) {
        o->cube_esp = argv[i + 1];
        adv = 2;
    } else if (strcmp(argv[i], "--cube-efield") == 0
               && i + 1 < argc) {
        o->cube_efield = argv[i + 1];
        adv = 2;
    } else if (strcmp(argv[i], "--cube-step") == 0 && i + 1 < argc) {
        o->cube_step = atof(argv[i + 1]);
        if (o->cube_step < 0.05) {
            o->cube_step = 0.05;
        }
        adv = 2;
    } else if (strcmp(argv[i], "--cube-pad") == 0 && i + 1 < argc) {
        o->cube_pad = atof(argv[i + 1]);
        if (o->cube_pad < 0.5) {
            o->cube_pad = 0.5;
        }
        adv = 2;
    }
    return adv;
}

static int parse_value_opt(
    int argc, char **argv, int i, CliOpts *o)
{
    int adv;
    adv = 0;
    if (strcmp(argv[i], "--unpaired") == 0 && i + 1 < argc) {
        o->unpaired = atoi(argv[i + 1]);
        adv = 2;
    } else if (strcmp(argv[i], "--maxent") == 0 && i + 1 < argc) {
        o->maxent_t = atof(argv[i + 1]);
        adv = 2;
    } else if (strcmp(argv[i], "--opt-steps") == 0 && i + 1 < argc) {
        o->opt_steps = atoi(argv[i + 1]);
        if (o->opt_steps < 1) {
            o->opt_steps = 1;
        }
        adv = 2;
    } else if (strcmp(argv[i], "--opt-out") == 0 && i + 1 < argc) {
        o->opt_out = argv[i + 1];
        adv = 2;
    } else {
        adv = parse_cube_opt(argc, argv, i, o);
    }
    return adv;
}

static int parse_flag_opt(const char *arg, CliOpts *o) {
    int ok;
    ok = 1;
    if (strcmp(arg, "--benchmark") == 0) {
        o->benchmark = 1;
    } else if (strcmp(arg, "--help") == 0
               || strcmp(arg, "-h") == 0) {
        o->show_help = 1;
    } else if (strcmp(arg, "--paired") == 0) {
        o->paired = 1;
    } else if (strcmp(arg, "--diffuse") == 0) {
        o->diff = 1;
    } else if (strcmp(arg, "--forces") == 0) {
        o->forces = 1;
    } else if (strcmp(arg, "--opt") == 0) {
        o->opt = 1;
    } else if (strcmp(arg, "--show-coord") == 0) {
        o->show_coord = 1;
    } else {
        ok = 0;
    }
    return ok;
}

static void parse_cli_opts(int argc, char **argv, CliOpts *o) {
    int i;
    memset(o, 0, sizeof(*o));
    o->opt_steps = 20;
    o->cube_step = 0.25;
    o->cube_pad = 4.0;
    i = 1;
    while (i < argc && !o->bad_arg) {
        int adv;
        adv = parse_value_opt(argc, argv, i, o);
        if (adv > 0) {
            i = i + adv;
        } else if (parse_flag_opt(argv[i], o)) {
            i = i + 1;
        } else if (argv[i][0] == '-') {
            printf("Error: unknown or incomplete option '%s'\n",
                   argv[i]);
            o->bad_arg = 1;
        } else if (o->xyz_path == NULL) {
            o->xyz_path = argv[i];
            i = i + 1;
        } else {
            printf("Error: unexpected extra argument '%s'\n", argv[i]);
            o->bad_arg = 1;
        }
    }
}

int main(int argc, char **argv) {
    CliOpts o;
    int rc;
    setvbuf(stdout, NULL, _IONBF, 0);
    rc = 0;
    parse_cli_opts(argc, argv, &o);
    if (o.bad_arg) {
        print_usage(argv[0]);
        rc = 1;
    } else if (o.show_help) {
        print_usage(argv[0]);
    } else if (argc < 2 || o.benchmark) {
        printf("Iris Pure Unified Field Theory (D F = J) + MaxEnt\n");
        printf("Polyatomic MV-FF Benchmark Suite\n");
        bench_n2_triple();
        bench_h2o_suite();
        bench_o2_magnetic();
        bench_ch4_atom();
        bench_water_dimer();
    } else if (o.xyz_path != NULL) {
        rc = run_cli_xyz(&o);
    } else {
        printf("Error: missing <file.xyz> input\n");
        print_usage(argv[0]);
        rc = 1;
    }
    return rc;
}
