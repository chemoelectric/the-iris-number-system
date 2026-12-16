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
 *                    [--maxent <T_K>]
 */

#include "mvff_types.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int elem_to_z(const char *sym) {
    int z;
    z = 0;
    if (strcmp(sym, "H") == 0) {
        z = 1;
    } else if (strcmp(sym, "He") == 0) {
        z = 2;
    } else if (strcmp(sym, "Li") == 0) {
        z = 3;
    } else if (strcmp(sym, "C") == 0) {
        z = 6;
    } else if (strcmp(sym, "N") == 0) {
        z = 7;
    } else if (strcmp(sym, "O") == 0) {
        z = 8;
    } else if (strcmp(sym, "F") == 0) {
        z = 9;
    } else if (strcmp(sym, "Ne") == 0) {
        z = 10;
    }
    return z;
}

static int read_xyz_file(const char *path, MvffMol *mol) {
    FILE *fp;
    int ok;
    int nat;
    char line[256];
    int i;
    ok = 0;
    memset(mol, 0, sizeof(*mol));
    fp = fopen(path, "r");
    if (fp != NULL) {
        if (fscanf(fp, "%d", &nat) == 1 && nat > 0
            && nat <= MVFF_MAX_ATOMS) {
            fgets(line, sizeof(line), fp);
            fgets(line, sizeof(line), fp);
            mol->natoms = nat;
            ok = 1;
            i = 0;
            while (i < nat && ok) {
                char sym[8];
                double ax;
                double ay;
                double az;
                if (fscanf(fp, "%7s %lf %lf %lf",
                           sym, &ax, &ay, &az) == 4) {
                    mol->atoms[i].z_nuc = elem_to_z(sym);
                    mol->atoms[i].x = ax * MVFF_BOHR_PER_ANG;
                    mol->atoms[i].y = ay * MVFF_BOHR_PER_ANG;
                    mol->atoms[i].z = az * MVFF_BOHR_PER_ANG;
                    if (mol->atoms[i].z_nuc == 0) {
                        ok = 0;
                    }
                } else {
                    ok = 0;
                }
                i = i + 1;
            }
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

static void shift_atom_coord(MvffAtom *at, int d, double delta) {
    if (d == 0) {
        at->x = at->x + delta;
    } else if (d == 1) {
        at->y = at->y + delta;
    } else {
        at->z = at->z + delta;
    }
}

static double compute_uft_forces(
    const MvffMol *mol, int n_up, int n_dn, int add_diff,
    int force_paired, double forces[MVFF_MAX_ATOMS][3])
{
    double h;
    double max_f;
    int a;
    int d;
    h = 5.0e-3;
    max_f = 0.0;
    a = 0;
    while (a < mol->natoms) {
        d = 0;
        while (d < 3) {
            MvffMol mp;
            MvffMol mm;
            double ep;
            double em;
            double f;
            mp = *mol;
            mm = *mol;
            shift_atom_coord(&mp.atoms[a], d, h);
            shift_atom_coord(&mm.atoms[a], d, -h);
            ep = eval_mol_uft_energy(&mp, n_up, n_dn, add_diff,
                                     0, force_paired, NULL);
            em = eval_mol_uft_energy(&mm, n_up, n_dn, add_diff,
                                     0, force_paired, NULL);
            f = -(ep - em) / (2.0 * h);
            forces[a][d] = f;
            if (fabs(f) > max_f) {
                max_f = fabs(f);
            }
            d = d + 1;
        }
        a = a + 1;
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

static void optimize_geometry(
    MvffMol *mol, int n_up, int n_dn, int add_diff,
    int force_paired, int max_steps)
{
    double forces[MVFF_MAX_ATOMS][3];
    double f_prev[MVFF_MAX_ATOMS][3];
    double dx[MVFF_MAX_ATOMS][3];
    double step;
    double e_cur;
    int has_prev;
    int it;
    step = 1.0;
    has_prev = 0;
    e_cur = eval_mol_uft_energy(mol, n_up, n_dn, add_diff,
                                0, force_paired, NULL);
    it = 0;
    while (it < max_steps) {
        double max_f;
        max_f = compute_uft_forces(mol, n_up, n_dn, add_diff,
                                   force_paired, forces);
        if (max_f < 1.5e-3) {
            it = max_steps;
        } else {
            MvffMol trial;
            double e_try;
            double sc;
            if (has_prev) {
                step = calc_bb_step(mol->natoms, dx, forces,
                                    f_prev, step);
            }
            sc = step;
            if (sc * max_f > 0.12) {
                sc = 0.12 / max_f;
            }
            apply_force_step(mol, forces, sc, &trial);
            e_try = eval_mol_uft_energy(&trial, n_up, n_dn, add_diff,
                                        0, force_paired, NULL);
            if (e_try < e_cur) {
                record_step_dx(mol->natoms, forces, sc, dx, f_prev);
                *mol = trial;
                e_cur = e_try;
                has_prev = 1;
            } else {
                step = 0.4 * sc;
                has_prev = 0;
            }
        }
        it = it + 1;
    }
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
    optimize_geometry(&m_opt, 5, 5, 0, 1, 16);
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

static void run_cli_xyz(
    const char *path, int unpaired, int force_paired,
    int add_diff, int do_forces, int do_opt, double maxent_t)
{
    MvffMol mol;
    if (!read_xyz_file(path, &mol)) {
        printf("Error: could not read XYZ file %s\n", path);
    } else {
        int ne;
        int n_up;
        int n_dn;
        MvffResult res;
        ne = total_electrons(&mol);
        n_up = (ne + unpaired) / 2;
        n_dn = ne - n_up;
        if (do_opt) {
            optimize_geometry(&mol, n_up, n_dn, add_diff,
                              force_paired, 16);
        }
        eval_mol_uft_energy(&mol, n_up, n_dn, add_diff,
                            (force_paired == 0) ? 1 : 0,
                            force_paired, &res);
        printf("XYZ: %s  (natoms=%d, N_+=%d, N_-=%d)\n",
               path, mol.natoms, n_up, n_dn);
        printf("  E_stat  = %.8f Ha\n", res.e_stat);
        printf("  E_fluct = %.8f Ha\n", res.e_fluct);
        printf("  E_UFT   = %.8f Ha\n", res.e_tot);
        printf("  Dipole  = %.4f D  (%.4f, %.4f, %.4f)\n",
               res.dip_mag, res.dip[0], res.dip[1], res.dip[2]);
        if (do_forces) {
            double forces[MVFF_MAX_ATOMS][3];
            double mf;
            int a;
            mf = compute_uft_forces(&mol, n_up, n_dn, add_diff,
                                    force_paired, forces);
            printf("  Nuclear forces (Ha/a0, max=%.5f):\n", mf);
            a = 0;
            while (a < mol.natoms) {
                printf("    atom %d (Z=%d): %+10.6f %+10.6f %+10.6f\n",
                       a, mol.atoms[a].z_nuc,
                       forces[a][0], forces[a][1], forces[a][2]);
                a = a + 1;
            }
        }
        if (maxent_t > 0.0 && mol.natoms >= 2) {
            double e_lv[7];
            MvffMaxEnt me;
            int k;
            k = 0;
            while (k < 7) {
                MvffMol mt;
                double sc;
                int a;
                mt = mol;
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
    }
}

typedef struct {
    int unpaired;
    int paired;
    int diff;
    int forces;
    int opt;
    double maxent_t;
} CliOpts;

static void parse_cli_opts(int argc, char **argv, CliOpts *o) {
    int i;
    memset(o, 0, sizeof(*o));
    i = 2;
    while (i < argc) {
        if (strcmp(argv[i], "--unpaired") == 0 && i + 1 < argc) {
            o->unpaired = atoi(argv[i + 1]);
            i = i + 2;
        } else if (strcmp(argv[i], "--maxent") == 0 && i + 1 < argc) {
            o->maxent_t = atof(argv[i + 1]);
            i = i + 2;
        } else {
            if (strcmp(argv[i], "--paired") == 0) {
                o->paired = 1;
            } else if (strcmp(argv[i], "--diffuse") == 0) {
                o->diff = 1;
            } else if (strcmp(argv[i], "--forces") == 0) {
                o->forces = 1;
            } else if (strcmp(argv[i], "--opt") == 0) {
                o->opt = 1;
            }
            i = i + 1;
        }
    }
}

int main(int argc, char **argv) {
    int rc;
    setvbuf(stdout, NULL, _IONBF, 0);
    rc = 0;
    if (argc < 2 || strcmp(argv[1], "--benchmark") == 0) {
        printf("Iris Pure Unified Field Theory (D F = J) + MaxEnt\n");
        printf("Polyatomic MV-FF Benchmark Suite\n");
        bench_n2_triple();
        bench_h2o_suite();
        bench_o2_magnetic();
        bench_ch4_atom();
        bench_water_dimer();
    } else {
        CliOpts o;
        parse_cli_opts(argc, argv, &o);
        run_cli_xyz(argv[1], o.unpaired, o.paired, o.diff,
                    o.forces, o.opt, o.maxent_t);
    }
    return rc;
}
