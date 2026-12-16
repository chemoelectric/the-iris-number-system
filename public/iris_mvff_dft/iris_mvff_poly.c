#include "mvff_types.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int symbol_to_z(const char *sym) {
    static const char *tbl[10] = {
        "H", "He", "Li", "Be", "B", "C", "N", "O", "F", "Ne"
    };
    int k;
    int z_res;
    char s0;
    char s1;
    z_res = 0;
    s0 = (char)toupper((unsigned char)sym[0]);
    s1 = (sym[1] != '\0') ? (char)tolower((unsigned char)sym[1]) : '\0';
    k = 0;
    while (k < 10) {
        char t0;
        char t1;
        t0 = tbl[k][0];
        t1 = tbl[k][1];
        if (s0 == t0 && s1 == t1) {
            z_res = k + 1;
        }
        k = k + 1;
    }
    return z_res;
}

static int parse_xyz_atom(FILE *fp, MvffAtom *at) {
    char line[256];
    char sym[16];
    double x;
    double y;
    double z;
    int zn;
    int ok;
    ok = 0;
    if (fgets(line, (int)sizeof(line), fp) != NULL
        && sscanf(line, "%15s %lf %lf %lf", sym, &x, &y, &z) == 4) {
        zn = symbol_to_z(sym);
        if (zn > 0) {
            at->z_nuc = zn;
            at->x = x * MVFF_BOHR_PER_ANG;
            at->y = y * MVFF_BOHR_PER_ANG;
            at->z = z * MVFF_BOHR_PER_ANG;
            ok = 1;
        }
    }
    return ok;
}

static int read_xyz_file(const char *path, MvffMol *mol) {
    FILE *fp;
    int ok;
    char line[256];
    int nat;
    int i;
    ok = 0;
    fp = fopen(path, "r");
    if (fp != NULL) {
        if (fgets(line, (int)sizeof(line), fp) != NULL
            && sscanf(line, "%d", &nat) == 1
            && nat > 0 && nat <= MVFF_MAX_ATOMS
            && fgets(line, (int)sizeof(line), fp) != NULL) {
            mol->natoms = nat;
            ok = 1;
            i = 0;
            while (i < nat && ok) {
                ok = parse_xyz_atom(fp, &mol->atoms[i]);
                i = i + 1;
            }
        }
        fclose(fp);
    }
    return ok;
}

static int count_core_pairs(const MvffMol *mol) {
    int nc;
    int i;
    nc = 0;
    i = 0;
    while (i < mol->natoms) {
        if (mol->atoms[i].z_nuc >= 3) {
            nc = nc + 1;
        }
        i = i + 1;
    }
    return nc;
}

static int total_electrons(const MvffMol *mol, int charge) {
    int ne;
    int i;
    ne = -charge;
    i = 0;
    while (i < mol->natoms) {
        ne = ne + mol->atoms[i].z_nuc;
        i = i + 1;
    }
    return ne;
}

static double prepare_initial_mos(
    const MvffMol *mol, int ne, int n_froz, int n_unp,
    int n_closed, int n_act_o, double *c0)
{
    double e_rhf;
    if (n_unp > 0) {
        int ndoub;
        ndoub = (ne - n_unp) / 2;
        e_rhf = mvff_run_rhf_frac(mol, ndoub, n_unp, c0);
        mvff_order_valence_virt(mol, c0, ndoub + n_unp);
    } else {
        int n_occ;
        n_occ = ne / 2;
        e_rhf = mvff_run_rhf(mol, n_occ, c0, NULL);
        if (n_act_o > 0) {
            int n_act_occ;
            n_act_occ = n_occ - n_closed;
            mvff_select_valence_active(
                mol, c0, n_froz, n_occ, n_act_occ,
                n_act_o - n_act_occ, 1);
            mvff_order_valence_virt(mol, c0, n_occ);
        }
    }
    return e_rhf;
}

static double eval_mol_energy(
    const MvffMol *geom, int add_diff, int charge, int mult,
    int n_act_e, int n_act_o, MvffResult *res_out,
    double *e_rhf_out, double *e_lda_out, int run_lda)
{
    MvffMol mol;
    int ne;
    int n_froz;
    int n_unp;
    int n_closed;
    int n_a;
    int n_b;
    double *c0;
    double e_rhf;
    double e_lda;
    double spin_pen;
    double target_s2;
    MvffResult res;
    mol.natoms = geom->natoms;
    memcpy(mol.atoms, geom->atoms, sizeof(mol.atoms));
    mvff_init_mol(&mol, add_diff, NULL);
    ne = total_electrons(&mol, charge);
    n_froz = count_core_pairs(&mol);
    n_unp = mult - 1;
    if (n_act_o > 0) {
        n_closed = (ne - n_act_e) / 2;
        n_a = (n_act_e + n_unp) / 2;
        n_b = (n_act_e - n_unp) / 2;
    } else {
        n_closed = (ne - n_unp) / 2;
        n_act_o = n_unp;
        n_a = n_unp;
        n_b = 0;
    }
    c0 = (double *)calloc((size_t)mol.nbf * (size_t)mol.nbf,
                          sizeof(double));
    e_rhf = prepare_initial_mos(
        &mol, ne, n_froz, n_unp, n_closed, n_act_o, c0);
    e_lda = 0.0;
    if (run_lda && n_unp == 0) {
        MvffGrid grid;
        mvff_init_grid(&mol, &grid);
        e_lda = mvff_run_rks_lda(&mol, &grid, ne / 2);
        mvff_free_grid(&grid);
    }
    target_s2 = 0.25 * (double)(mult * mult - 1);
    spin_pen = (mult == 1 && n_act_o > 0) ? 1.5 : 0.0;
    mvff_run_cluster(&mol, n_froz, n_closed, n_act_o, n_a, n_b,
                     spin_pen, target_s2, c0, &res, NULL);
    if (res_out != NULL) {
        *res_out = res;
    }
    if (e_rhf_out != NULL) {
        *e_rhf_out = e_rhf;
    }
    if (e_lda_out != NULL) {
        *e_lda_out = e_lda;
    }
    free(c0);
    mvff_free_mol(&mol);
    return res.e_tot;
}

static void compute_cart_forces(
    const MvffMol *geom, int add_diff, int charge, int mult,
    int n_act_e, int n_act_o, double *forces)
{
    double h;
    int a;
    int d;
    h = 0.005;
    a = 0;
    while (a < geom->natoms) {
        d = 0;
        while (d < 3) {
            MvffMol gp;
            MvffMol gm;
            double ep;
            double em;
            gp = *geom;
            gm = *geom;
            if (d == 0) {
                gp.atoms[a].x = gp.atoms[a].x + h;
                gm.atoms[a].x = gm.atoms[a].x - h;
            } else if (d == 1) {
                gp.atoms[a].y = gp.atoms[a].y + h;
                gm.atoms[a].y = gm.atoms[a].y - h;
            } else {
                gp.atoms[a].z = gp.atoms[a].z + h;
                gm.atoms[a].z = gm.atoms[a].z - h;
            }
            ep = eval_mol_energy(&gp, add_diff, charge, mult,
                                 n_act_e, n_act_o, NULL, NULL, NULL, 0);
            em = eval_mol_energy(&gm, add_diff, charge, mult,
                                 n_act_e, n_act_o, NULL, NULL, NULL, 0);
            forces[a * 3 + d] = -(ep - em) / (2.0 * h);
            d = d + 1;
        }
        a = a + 1;
    }
}

static void displace_geom(
    const MvffMol *src, const double *forces, double sc, MvffMol *dst)
{
    int a;
    *dst = *src;
    a = 0;
    while (a < src->natoms) {
        dst->atoms[a].x = dst->atoms[a].x + sc * forces[a * 3 + 0];
        dst->atoms[a].y = dst->atoms[a].y + sc * forces[a * 3 + 1];
        dst->atoms[a].z = dst->atoms[a].z + sc * forces[a * 3 + 2];
        a = a + 1;
    }
}

static void optimize_cartesian(
    MvffMol *geom, int add_diff, int charge, int mult,
    int n_act_e, int n_act_o)
{
    double forces[MVFF_MAX_ATOMS * 3];
    double step_sz;
    double e_cur;
    int it;
    step_sz = 0.35;
    e_cur = eval_mol_energy(geom, add_diff, charge, mult,
                            n_act_e, n_act_o, NULL, NULL, NULL, 0);
    printf("Cartesian Geometry Optimization (MV-FF Forces):\n");
    it = 0;
    while (it < 15) {
        double fmax;
        int a;
        MvffMol trial;
        double e_try;
        compute_cart_forces(geom, add_diff, charge, mult,
                            n_act_e, n_act_o, forces);
        fmax = 0.0;
        a = 0;
        while (a < geom->natoms * 3) {
            if (fabs(forces[a]) > fmax) {
                fmax = fabs(forces[a]);
            }
            a = a + 1;
        }
        printf("  Iter %2d: E_MVFF = %12.6f Ha   max|F| = %.5f Ha/a0\n",
               it, e_cur, fmax);
        if (fmax < 5e-4) {
            it = 15;
        } else {
            double sc;
            sc = step_sz;
            if (sc * fmax > 0.15) {
                sc = 0.15 / fmax;
            }
            displace_geom(geom, forces, sc, &trial);
            e_try = eval_mol_energy(&trial, add_diff, charge, mult,
                                    n_act_e, n_act_o, NULL, NULL,
                                    NULL, 0);
            if (e_try < e_cur) {
                *geom = trial;
                e_cur = e_try;
                step_sz = step_sz * 1.15;
            } else {
                step_sz = step_sz * 0.4;
            }
        }
        it = it + 1;
    }
    printf("Optimized Coordinates (Angstrom):\n");
    it = 0;
    while (it < geom->natoms) {
        printf("  Z=%2d  %10.5f  %10.5f  %10.5f\n",
               geom->atoms[it].z_nuc,
               geom->atoms[it].x / MVFF_BOHR_PER_ANG,
               geom->atoms[it].y / MVFF_BOHR_PER_ANG,
               geom->atoms[it].z / MVFF_BOHR_PER_ANG);
        it = it + 1;
    }
}

static void bench_n2(void) {
    MvffMol nat;
    double *c0;
    MvffResult rn;
    double e_inf;
    static const double r_grid[7] = {
        1.850, 2.074, 2.400, 3.000, 4.000, 5.500, 7.000
    };
    int k;
    printf("=== BENCHMARK 1: N2 TRIPLE-BOND BREAKING (6-31G*, 6e/6o)"
           " ===\n");
    nat.natoms = 1;
    nat.atoms[0].z_nuc = 7;
    nat.atoms[0].x = 0.0;
    nat.atoms[0].y = 0.0;
    nat.atoms[0].z = 0.0;
    mvff_init_mol(&nat, 0, NULL);
    c0 = (double *)calloc((size_t)nat.nbf * (size_t)nat.nbf,
                          sizeof(double));
    mvff_run_rhf_frac(&nat, 2, 3, c0);
    mvff_run_cluster(&nat, 1, 2, 3, 3, 0, 0.0, 3.75, c0, &rn, NULL);
    e_inf = 2.0 * rn.e_tot;
    printf("2 * N(^4S) limit: E_CAS=%.6f  E_MVFF=%.6f Ha\n",
           2.0 * rn.e_cas, e_inf);
    free(c0);
    mvff_free_mol(&nat);
    printf("R(a0)   E_RHF         E_RKS_LDA     E_CAS(6,6)"
           "    E_MVFF        dE_MVFF(kcal)\n");
    k = 0;
    while (k < 7) {
        double r;
        MvffMol m;
        MvffGrid g;
        double e_rhf;
        double e_lda;
        MvffResult res;
        r = r_grid[k];
        m.natoms = 2;
        m.atoms[0].z_nuc = 7;
        m.atoms[0].x = 0.0;
        m.atoms[0].y = 0.0;
        m.atoms[0].z = -0.5 * r;
        m.atoms[1].z_nuc = 7;
        m.atoms[1].x = 0.0;
        m.atoms[1].y = 0.0;
        m.atoms[1].z = 0.5 * r;
        mvff_init_mol(&m, 0, NULL);
        mvff_init_grid(&m, &g);
        c0 = (double *)calloc((size_t)m.nbf * (size_t)m.nbf,
                              sizeof(double));
        e_rhf = mvff_run_rhf(&m, 7, c0, NULL);
        e_lda = mvff_run_rks_lda(&m, &g, 7);
        if (r >= 3.0) {
            mvff_run_rhf_frac(&m, 4, 6, c0);
        } else {
            mvff_order_valence_virt(&m, c0, 7);
        }
        mvff_run_cluster(&m, 2, 4, 6, 3, 3, 1.5, 0.0, c0, &res, NULL);
        printf("%5.3f  %12.6f  %12.6f  %12.6f  %12.6f  %+8.2f\n",
               r, e_rhf, e_lda, res.e_cas, res.e_tot,
               (res.e_tot - e_inf) * MVFF_HA_TO_KCAL);
        free(c0);
        mvff_free_grid(&g);
        mvff_free_mol(&m);
        k = k + 1;
    }
}

static void bench_h2o_angle_and_stretch(void) {
    static const double angs[5] = {95.0, 100.0, 104.5, 110.0, 118.0};
    static const double rohs[5] = {1.8089, 2.400, 3.200, 4.500, 6.000};
    MvffMol oa;
    MvffMol ha;
    double *c0;
    MvffResult ro;
    MvffResult rh;
    double e_inf;
    int k;
    printf("\n=== BENCHMARK 2A: H2O BENT ANGLE & DIPOLE (6-31+G**)"
           " ===\n");
    printf("Ang     E_RHF         E_RKS_LDA     E_CAS(4,4)"
           "    E_MVFF        Dip(D)\n");
    k = 0;
    while (k < 5) {
        double th;
        double r;
        MvffMol m;
        MvffGrid g;
        double e_rhf;
        double e_lda;
        MvffResult res;
        th = angs[k] * MVFF_PI / 180.0;
        r = 1.8089;
        m.natoms = 3;
        m.atoms[0].z_nuc = 8;
        m.atoms[0].x = 0.0;
        m.atoms[0].y = 0.0;
        m.atoms[0].z = 0.0;
        m.atoms[1].z_nuc = 1;
        m.atoms[1].x = r * sin(0.5 * th);
        m.atoms[1].y = 0.0;
        m.atoms[1].z = r * cos(0.5 * th);
        m.atoms[2].z_nuc = 1;
        m.atoms[2].x = -r * sin(0.5 * th);
        m.atoms[2].y = 0.0;
        m.atoms[2].z = r * cos(0.5 * th);
        mvff_init_mol(&m, 1, NULL);
        mvff_init_grid(&m, &g);
        c0 = (double *)calloc((size_t)m.nbf * (size_t)m.nbf,
                              sizeof(double));
        e_rhf = mvff_run_rhf(&m, 5, c0, NULL);
        e_lda = mvff_run_rks_lda(&m, &g, 5);
        mvff_select_valence_active(&m, c0, 1, 5, 2, 2, 1);
        mvff_order_valence_virt(&m, c0, 5);
        mvff_run_cluster(&m, 1, 3, 4, 2, 2, 1.5, 0.0, c0, &res, NULL);
        printf("%5.1f  %12.6f  %12.6f  %12.6f  %12.6f  %6.3f\n",
               angs[k], e_rhf, e_lda, res.e_cas, res.e_tot,
               res.dip_mag);
        free(c0);
        mvff_free_grid(&g);
        mvff_free_mol(&m);
        k = k + 1;
    }
    printf("\n=== BENCHMARK 2B: H2O DOUBLE O-H BREAKING (6-31G**)"
           " ===\n");
    oa.natoms = 1;
    oa.atoms[0].z_nuc = 8;
    oa.atoms[0].x = 0.0;
    oa.atoms[0].y = 0.0;
    oa.atoms[0].z = 0.0;
    mvff_init_mol(&oa, 0, NULL);
    c0 = (double *)calloc((size_t)oa.nbf * (size_t)oa.nbf,
                          sizeof(double));
    mvff_run_rhf_frac(&oa, 3, 2, c0);
    mvff_run_cluster(&oa, 1, 3, 2, 2, 0, 0.0, 2.0, c0, &ro, NULL);
    free(c0);
    mvff_free_mol(&oa);
    ha.natoms = 1;
    ha.atoms[0].z_nuc = 1;
    ha.atoms[0].x = 0.0;
    ha.atoms[0].y = 0.0;
    ha.atoms[0].z = 0.0;
    mvff_init_mol(&ha, 0, NULL);
    c0 = (double *)calloc((size_t)ha.nbf * (size_t)ha.nbf,
                          sizeof(double));
    mvff_run_rhf_frac(&ha, 0, 1, c0);
    mvff_run_cluster(&ha, 0, 0, 1, 1, 0, 0.0, 0.75, c0, &rh, NULL);
    free(c0);
    mvff_free_mol(&ha);
    e_inf = ro.e_tot + 2.0 * rh.e_tot;
    printf("O(^3P) + 2 H(^2S) limit: E_MVFF = %.6f Ha\n", e_inf);
    printf("R_OH(a0)  E_RHF         E_RKS_LDA     E_MVFF"
           "        dE_MVFF(kcal)\n");
    k = 0;
    while (k < 5) {
        double r;
        double th;
        MvffMol m;
        MvffGrid g;
        double e_rhf;
        double e_lda;
        MvffResult res;
        r = rohs[k];
        th = 104.5 * MVFF_PI / 180.0;
        m.natoms = 3;
        m.atoms[0].z_nuc = 8;
        m.atoms[0].x = 0.0;
        m.atoms[0].y = 0.0;
        m.atoms[0].z = 0.0;
        m.atoms[1].z_nuc = 1;
        m.atoms[1].x = r * sin(0.5 * th);
        m.atoms[1].y = 0.0;
        m.atoms[1].z = r * cos(0.5 * th);
        m.atoms[2].z_nuc = 1;
        m.atoms[2].x = -r * sin(0.5 * th);
        m.atoms[2].y = 0.0;
        m.atoms[2].z = r * cos(0.5 * th);
        mvff_init_mol(&m, 0, NULL);
        mvff_init_grid(&m, &g);
        c0 = (double *)calloc((size_t)m.nbf * (size_t)m.nbf,
                              sizeof(double));
        e_rhf = mvff_run_rhf(&m, 5, c0, NULL);
        e_lda = mvff_run_rks_lda(&m, &g, 5);
        if (r >= 3.6) {
            mvff_run_rhf_frac(&m, 3, 4, c0);
        } else {
            mvff_select_valence_active(&m, c0, 1, 5, 2, 2, 1);
            mvff_order_valence_virt(&m, c0, 5);
        }
        mvff_run_cluster(&m, 1, 3, 4, 2, 2, 1.5, 0.0, c0, &res, NULL);
        printf("%6.4f   %12.6f  %12.6f  %12.6f  %+8.2f\n",
               r, e_rhf, e_lda, res.e_tot,
               (res.e_tot - e_inf) * MVFF_HA_TO_KCAL);
        free(c0);
        mvff_free_grid(&g);
        mvff_free_mol(&m);
        k = k + 1;
    }
}

static void bench_o2_magnetic(void) {
    MvffMol m;
    double *c0;
    double *copt;
    MvffResult rt;
    MvffResult rs;
    double ua[MVFF_MAX_BF];
    double ub[MVFF_MAX_BF];
    double dss;
    int mu;
    printf("\n=== BENCHMARK 3: O2 OPEN-SHELL TRIPLET/SINGLET & 3D"
           " MAGNETIC (J, B) ===\n");
    m.natoms = 2;
    m.atoms[0].z_nuc = 8;
    m.atoms[0].x = 0.0;
    m.atoms[0].y = 0.0;
    m.atoms[0].z = -1.141;
    m.atoms[1].z_nuc = 8;
    m.atoms[1].x = 0.0;
    m.atoms[1].y = 0.0;
    m.atoms[1].z = 1.141;
    mvff_init_mol(&m, 0, NULL);
    c0 = (double *)calloc((size_t)m.nbf * (size_t)m.nbf,
                          sizeof(double));
    copt = (double *)calloc((size_t)m.nbf * (size_t)m.nbf,
                            sizeof(double));
    mvff_run_rhf_frac(&m, 7, 2, c0);
    mvff_order_valence_virt(&m, c0, 9);
    mvff_run_cluster(&m, 2, 4, 6, 5, 3, 0.0, 2.0, c0, &rt, copt);
    mvff_run_cluster(&m, 2, 4, 6, 4, 4, 1.5, 0.0, c0, &rs, NULL);
    mu = 0;
    while (mu < m.nbf) {
        ua[mu] = copt[mu * m.nbf + 7];
        ub[mu] = copt[mu * m.nbf + 8];
        mu = mu + 1;
    }
    dss = mvff_o2_magnetic_dss(&m, ua, ub);
    printf("O2 Triplet (^3Sigma_g-): E_CAS=%.6f  E_MVFF=%.6f"
           "  <S^2>=%.4f\n", rt.e_cas, rt.e_tot, rt.s2_val);
    printf("O2 Singlet (^1Delta_g ): E_CAS=%.6f  E_MVFF=%.6f"
           "  <S^2>=%.4f\n", rs.e_cas, rs.e_tot, rs.s2_val);
    printf("Triplet-Singlet Gap: CAS = %.2f kcal/mol,"
           " MV-FF = %.2f kcal/mol (Exp: 22.5 kcal/mol)\n",
           (rs.e_cas - rt.e_cas) * MVFF_HA_TO_KCAL,
           (rs.e_tot - rt.e_tot) * MVFF_HA_TO_KCAL);
    printf("3D Magnetic Current-Bivector (J, B) Spin-Spin D_SS"
           " = %+.3f cm^-1 (CBS ref: +1.44 cm^-1)\n", dss);
    free(c0);
    free(copt);
    mvff_free_mol(&m);
}

static void eval_dimer_part(
    const MvffAtom d_atoms[6], const int *ghost, int n_occ,
    int n_froz, double *e_rhf, double *e_lda, double *e_mvff)
{
    MvffMol m;
    MvffGrid g;
    double *c0;
    MvffResult res;
    m.natoms = 6;
    memcpy(m.atoms, d_atoms, 6 * sizeof(MvffAtom));
    mvff_init_mol(&m, 1, ghost);
    mvff_init_grid(&m, &g);
    c0 = (double *)calloc((size_t)m.nbf * (size_t)m.nbf,
                          sizeof(double));
    *e_rhf = mvff_run_rhf(&m, n_occ, c0, NULL);
    *e_lda = mvff_run_rks_lda(&m, &g, n_occ);
    mvff_run_cluster(&m, n_froz, n_occ, 0, 0, 0, 0.0, 0.0,
                     c0, &res, NULL);
    *e_mvff = res.e_tot;
    free(c0);
    mvff_free_grid(&g);
    mvff_free_mol(&m);
}

static void bench_water_dimer(void) {
    static const double roos[5] = {5.00, 5.50, 6.00, 7.00, 10.00};
    static const int ga[6] = {0, 0, 0, 1, 1, 1};
    static const int gb[6] = {1, 1, 1, 0, 0, 0};
    double roh;
    double th;
    double tilt;
    int k;
    roh = 1.8089;
    th = 104.52 * MVFF_PI / 180.0;
    tilt = 57.0 * MVFF_PI / 180.0;
    printf("\n=== BENCHMARK 4: (H2O)2 COUNTERPOISE H-BOND"
           " (6-31+G**, BSSE-FREE) ===\n");
    printf("R_OO(a0)  dE_RHF_CP     dE_LDA_CP     dE_MVFF_CP"
           "    (CBS ref: -5.02 kcal at 5.50 a0)\n");
    k = 0;
    while (k < 5) {
        double r;
        double hz;
        double hx;
        double hy;
        MvffAtom da[6];
        double ed_r;
        double ed_l;
        double ed_m;
        double ea_r;
        double ea_l;
        double ea_m;
        double eb_r;
        double eb_l;
        double eb_m;
        r = roos[k];
        hz = roh * cos(0.5 * th) * cos(tilt);
        hx = -roh * cos(0.5 * th) * sin(tilt);
        hy = roh * sin(0.5 * th);
        da[0].z_nuc = 8; da[0].x = 0.0; da[0].y = 0.0; da[0].z = 0.0;
        da[1].z_nuc = 1; da[1].x = 0.0; da[1].y = 0.0; da[1].z = roh;
        da[2].z_nuc = 1;
        da[2].x = roh * sin(th);
        da[2].y = 0.0;
        da[2].z = roh * cos(th);
        da[3].z_nuc = 8; da[3].x = 0.0; da[3].y = 0.0; da[3].z = r;
        da[4].z_nuc = 1; da[4].x = hx; da[4].y = hy; da[4].z = r + hz;
        da[5].z_nuc = 1; da[5].x = hx; da[5].y = -hy; da[5].z = r + hz;
        eval_dimer_part(da, NULL, 10, 2, &ed_r, &ed_l, &ed_m);
        eval_dimer_part(da, ga, 5, 1, &ea_r, &ea_l, &ea_m);
        eval_dimer_part(da, gb, 5, 1, &eb_r, &eb_l, &eb_m);
        printf("%6.2f    %+9.2f     %+9.2f     %+9.2f\n",
               r, (ed_r - ea_r - eb_r) * MVFF_HA_TO_KCAL,
               (ed_l - ea_l - eb_l) * MVFF_HA_TO_KCAL,
               (ed_m - ea_m - eb_m) * MVFF_HA_TO_KCAL);
        k = k + 1;
    }
}

static double eval_h2o_pt(double roh, double th) {
    MvffMol m;
    double *c0;
    MvffResult res;
    m.natoms = 3;
    m.atoms[0].z_nuc = 8;
    m.atoms[0].x = 0.0;
    m.atoms[0].y = 0.0;
    m.atoms[0].z = 0.0;
    m.atoms[1].z_nuc = 1;
    m.atoms[1].x = roh * sin(0.5 * th);
    m.atoms[1].y = 0.0;
    m.atoms[1].z = roh * cos(0.5 * th);
    m.atoms[2].z_nuc = 1;
    m.atoms[2].x = -roh * sin(0.5 * th);
    m.atoms[2].y = 0.0;
    m.atoms[2].z = roh * cos(0.5 * th);
    mvff_init_mol(&m, 0, NULL);
    c0 = (double *)calloc((size_t)m.nbf * (size_t)m.nbf,
                          sizeof(double));
    mvff_run_rhf(&m, 5, c0, NULL);
    mvff_select_valence_active(&m, c0, 1, 5, 2, 2, 1);
    mvff_order_valence_virt(&m, c0, 5);
    mvff_run_cluster(&m, 1, 3, 4, 2, 2, 1.5, 0.0, c0, &res, NULL);
    free(c0);
    mvff_free_mol(&m);
    return res.e_tot;
}

static void bench_h2o_opt(void) {
    double r;
    double th;
    double dr;
    double dth;
    int step;
    printf("\n=== BENCHMARK 5: H2O GEOMETRY OPTIMIZATION"
           " (MV-FF FORCES) ===\n");
    r = 2.15;
    th = 122.0 * MVFF_PI / 180.0;
    dr = 0.005;
    dth = 0.005;
    step = 0;
    while (step < 8) {
        double e0;
        double epr;
        double emr;
        double ept;
        double emt;
        double gr;
        double gt;
        double hrr;
        double htt;
        e0 = eval_h2o_pt(r, th);
        epr = eval_h2o_pt(r + dr, th);
        emr = eval_h2o_pt(r - dr, th);
        ept = eval_h2o_pt(r, th + dth);
        emt = eval_h2o_pt(r, th - dth);
        gr = (epr - emr) / (2.0 * dr);
        gt = (ept - emt) / (2.0 * dth);
        hrr = (epr - 2.0 * e0 + emr) / (dr * dr);
        htt = (ept - 2.0 * e0 + emt) / (dth * dth);
        printf("Step %d: R_OH=%.4f a0  theta=%6.2f deg"
               "  E=%.6f Ha  |g_r|=%.5f  |g_th|=%.5f\n",
               step, r, th * 180.0 / MVFF_PI, e0, fabs(gr), fabs(gt));
        if (fabs(gr) < 1e-4 && fabs(gt) < 1e-4) {
            step = 8;
        } else {
            double sr;
            double st;
            if (hrr < 0.2) {
                hrr = 0.2;
            }
            if (htt < 0.05) {
                htt = 0.05;
            }
            sr = -gr / hrr;
            st = -gt / htt;
            if (sr > 0.25) {
                sr = 0.25;
            } else if (sr < -0.25) {
                sr = -0.25;
            }
            if (st > 0.20) {
                st = 0.20;
            } else if (st < -0.20) {
                st = -0.20;
            }
            r = r + sr;
            th = th + st;
        }
        step = step + 1;
    }
    printf("Exp H2O geometry: R_OH = 1.8089 a0 (0.9572 A),"
           " theta = 104.52 deg\n");
}

static void print_usage(void) {
    printf("Iris Direct-Sheath MV-FF Polyatomic Engine (C99)\n");
    printf("Usage:\n");
    printf("  iris_mvff_poly --benchmark\n");
    printf("  iris_mvff_poly molecule.xyz [options]\n");
    printf("Options:\n");
    printf("  --diffuse         Use 6-31+G(d,p) diffuse shells\n");
    printf("  --charge Q        Net molecular charge (default 0)\n");
    printf("  --mult M          Spin multiplicity 2S+1 (default 1)\n");
    printf("  --active E,O      Active cluster electrons,orbitals\n");
    printf("  --forces          Compute Cartesian forces (Ha/a0)\n");
    printf("  --opt             Optimize Cartesian geometry\n");
}

typedef struct {
    int add_diff;
    int charge;
    int mult;
    int act_e;
    int act_o;
    int do_forces;
    int do_opt;
} CliOpts;

static int parse_one_arg(
    int argc, char **argv, int i, CliOpts *opt)
{
    int step;
    step = 1;
    if (strcmp(argv[i], "--diffuse") == 0) {
        opt->add_diff = 1;
    } else if (strcmp(argv[i], "--forces") == 0) {
        opt->do_forces = 1;
    } else if (strcmp(argv[i], "--opt") == 0) {
        opt->do_opt = 1;
    } else if (i + 1 < argc) {
        if (strcmp(argv[i], "--charge") == 0) {
            opt->charge = atoi(argv[i + 1]);
            step = 2;
        } else if (strcmp(argv[i], "--mult") == 0) {
            opt->mult = atoi(argv[i + 1]);
            step = 2;
        } else if (strcmp(argv[i], "--active") == 0) {
            (void)sscanf(argv[i + 1], "%d,%d",
                         &opt->act_e, &opt->act_o);
            step = 2;
        }
    }
    return step;
}

static void parse_cli_args(int argc, char **argv, CliOpts *opt) {
    int i;
    memset(opt, 0, sizeof(CliOpts));
    opt->mult = 1;
    i = 2;
    while (i < argc) {
        i = i + parse_one_arg(argc, argv, i, opt);
    }
}

static void print_xyz_forces(
    const MvffMol *mol, const CliOpts *opt)
{
    double f[MVFF_MAX_ATOMS * 3];
    int a;
    compute_cart_forces(mol, opt->add_diff, opt->charge, opt->mult,
                        opt->act_e, opt->act_o, f);
    printf("Cartesian Nuclear Forces (Ha/Bohr):\n");
    a = 0;
    while (a < mol->natoms) {
        printf("  Atom %2d (Z=%2d): %+10.6f %+10.6f %+10.6f\n",
               a + 1, mol->atoms[a].z_nuc,
               f[a * 3 + 0], f[a * 3 + 1], f[a * 3 + 2]);
        a = a + 1;
    }
}

static int run_xyz_cli(int argc, char **argv) {
    const char *xyz_path;
    CliOpts opt;
    int rc;
    MvffMol mol;
    xyz_path = argv[1];
    parse_cli_args(argc, argv, &opt);
    rc = 0;
    if (!read_xyz_file(xyz_path, &mol)) {
        printf("Error: could not read XYZ file '%s'\n", xyz_path);
        rc = 1;
    } else {
        MvffResult res;
        double e_rhf;
        double e_lda;
        eval_mol_energy(&mol, opt.add_diff, opt.charge, opt.mult,
                        opt.act_e, opt.act_o, &res, &e_rhf, &e_lda, 1);
        printf("Molecule: %s (%d atoms, charge=%d, mult=%d, %s)\n",
               xyz_path, mol.natoms, opt.charge, opt.mult,
               opt.add_diff ? "6-31+G(d,p)" : "6-31G(d,p)");
        printf("  E_RHF      = %14.6f Ha\n", e_rhf);
        if (opt.mult == 1) {
            printf("  E_RKS_LDA  = %14.6f Ha\n", e_lda);
        }
        printf("  E_CAS      = %14.6f Ha   (<S^2> = %.4f)\n",
               res.e_cas, res.s2_val);
        printf("  E_dyn      = %14.6f Ha\n", res.e_dyn);
        printf("  E_MVFF     = %14.6f Ha\n", res.e_tot);
        printf("  Dipole     = %10.4f Debye\n", res.dip_mag);
        if (opt.do_forces) {
            print_xyz_forces(&mol, &opt);
        }
        if (opt.do_opt) {
            optimize_cartesian(&mol, opt.add_diff, opt.charge, opt.mult,
                               opt.act_e, opt.act_o);
        }
    }
    return rc;
}

int main(int argc, char **argv) {
    int rc;
    rc = 0;
    if (argc < 2) {
        print_usage();
    } else if (strcmp(argv[1], "--benchmark") == 0) {
        bench_n2();
        bench_h2o_angle_and_stretch();
        bench_o2_magnetic();
        bench_water_dimer();
        bench_h2o_opt();
    } else {
        rc = run_xyz_cli(argc, argv);
    }
    return rc;
}
