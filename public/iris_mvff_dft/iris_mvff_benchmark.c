/*
 * iris_mvff_benchmark.c
 *
 * Parameter-free C99 diatomic benchmark comparing the Pure Unified
 * Field Theory (D F = J) + Jaynesian MaxEnt Multivector Field
 * Functional (MV-FF) against external Restricted Hartree-Fock (RHF)
 * and Restricted Kohn-Sham LDA (Slater + VWN5) baselines on four
 * canonical diatomic tests:
 *
 *   1. H2+ dissociation (exact zero self-interaction error)
 *   2. H2  covalent bond stretch (neutral atomic dissociation)
 *   3. He2 counterpoise-corrected van der Waals well (6-31+G**)
 *   4. LiH polar bond stretch and permanent dipole turnaround
 */

#include "mvff_types.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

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

static void run_bench_h2plus(void) {
    static const double rs[5] = {1.50, 2.00, 3.00, 5.00, 10.00};
    double e_h;
    int i;
    e_h = eval_atom_uft(1, 1, 0);
    printf("\n=== 1. H2+ Dissociation (6-31G**, Pure UFT) ===\n");
    printf("Isolated H atom: E_UFT = %.6f Ha\n", e_h);
    printf("  R(a0)      E_stat(Ha)   E_fluct(Ha)   dE_UFT(kcal)\n");
    i = 0;
    while (i < 5) {
        MvffMol m;
        MvffResult r;
        memset(&m, 0, sizeof(m));
        m.natoms = 2;
        m.atoms[0].z_nuc = 1;
        m.atoms[0].z = -0.5 * rs[i];
        m.atoms[1].z_nuc = 1;
        m.atoms[1].z = 0.5 * rs[i];
        mvff_init_mol(&m, 0, NULL);
        mvff_solve_uft(&m, 1, 0, 0, 0, &r, NULL, NULL);
        printf("%7.2f  %12.6f  %12.6f  %12.2f\n",
               rs[i], r.e_stat, r.e_fluct,
               (r.e_tot - e_h) * MVFF_HA_TO_KCAL);
        mvff_free_mol(&m);
        i = i + 1;
    }
}

static void run_bench_h2(void) {
    static const double rs[5] = {1.40, 2.20, 3.00, 5.00, 10.00};
    double e_2h;
    int i;
    e_2h = 2.0 * eval_atom_uft(1, 1, 0);
    printf("\n=== 2. H2 Covalent Stretch (6-31G**, Pure UFT) ===\n");
    printf("2 * H atom: E_UFT = %.6f Ha\n", e_2h);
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
        m.atoms[0].z_nuc = 1;
        m.atoms[0].z = -0.5 * rs[i];
        m.atoms[1].z_nuc = 1;
        m.atoms[1].z = 0.5 * rs[i];
        mvff_init_mol(&m, 0, NULL);
        mvff_init_grid(&m, &g);
        mvff_solve_uft(&m, 1, 1, 1, 0, &r, NULL, NULL);
        e_rhf = mvff_run_rhf(&m, 1, NULL, NULL);
        e_lda = mvff_run_rks_lda(&m, &g, 1);
        printf("%7.2f  %12.6f  %12.2f  %+7.2f  %+7.2f\n",
               rs[i], r.e_tot,
               (r.e_tot - e_2h) * MVFF_HA_TO_KCAL,
               (e_rhf - e_2h) * MVFF_HA_TO_KCAL,
               (e_lda - e_2h) * MVFF_HA_TO_KCAL);
        mvff_free_grid(&g);
        mvff_free_mol(&m);
        i = i + 1;
    }
}

static void run_bench_he2(void) {
    static const double rs[6] = {4.50, 5.00, 5.60, 6.00, 7.00, 10.00};
    int gh_a[2];
    int gh_b[2];
    int i;
    gh_a[0] = 0;
    gh_a[1] = 1;
    gh_b[0] = 1;
    gh_b[1] = 0;
    printf("\n=== 3. He2 Counterpoise Dispersion (6-31+G**) ===\n");
    printf("  R(a0)   dE_stat(K)   dE_fluct(K)   dE_UFT(K)   dE_RHF\n");
    i = 0;
    while (i < 6) {
        MvffMol dm;
        MvffMol ma;
        MvffMol mb;
        MvffResult rd;
        MvffResult ra;
        MvffResult rb;
        double rhf_d;
        double rhf_a;
        double rhf_b;
        memset(&dm, 0, sizeof(dm));
        dm.natoms = 2;
        dm.atoms[0].z_nuc = 2;
        dm.atoms[0].z = -0.5 * rs[i];
        dm.atoms[1].z_nuc = 2;
        dm.atoms[1].z = 0.5 * rs[i];
        ma = dm;
        mb = dm;
        mvff_init_mol(&dm, 1, NULL);
        mvff_init_mol(&ma, 1, gh_a);
        mvff_init_mol(&mb, 1, gh_b);
        mvff_solve_uft(&dm, 2, 2, 0, 1, &rd, NULL, NULL);
        mvff_solve_uft(&ma, 1, 1, 0, 1, &ra, NULL, NULL);
        mvff_solve_uft(&mb, 1, 1, 0, 1, &rb, NULL, NULL);
        rhf_d = mvff_run_rhf(&dm, 2, NULL, NULL);
        rhf_a = mvff_run_rhf(&ma, 1, NULL, NULL);
        rhf_b = mvff_run_rhf(&mb, 1, NULL, NULL);
        printf("%7.2f  %+10.2f  %+11.2f  %+10.2f  %+8.2f\n",
               rs[i],
               (rd.e_stat - ra.e_stat - rb.e_stat) * MVFF_HA_TO_KELVIN,
               (rd.e_fluct - ra.e_fluct - rb.e_fluct)
               * MVFF_HA_TO_KELVIN,
               (rd.e_tot - ra.e_tot - rb.e_tot) * MVFF_HA_TO_KELVIN,
               (rhf_d - rhf_a - rhf_b) * MVFF_HA_TO_KELVIN);
        mvff_free_mol(&dm);
        mvff_free_mol(&ma);
        mvff_free_mol(&mb);
        i = i + 1;
    }
}

static void run_bench_lih(void) {
    static const double rs[5] = {3.015, 4.50, 6.00, 8.00, 12.00};
    double e_at;
    int i;
    e_at = eval_atom_uft(3, 2, 1) + eval_atom_uft(1, 1, 0);
    printf("\n=== 4. LiH Polar Dissociation (6-31G**, Pure UFT) ===\n");
    printf("Li + H atoms: E_UFT = %.6f Ha\n", e_at);
    printf("  R(a0)      E_UFT(Ha)   dE_UFT(kcal)  Dip(D)  dE_RHF\n");
    i = 0;
    while (i < 5) {
        MvffMol m;
        MvffResult r;
        double e_rhf;
        memset(&m, 0, sizeof(m));
        m.natoms = 2;
        m.atoms[0].z_nuc = 3;
        m.atoms[0].z = 0.0;
        m.atoms[1].z_nuc = 1;
        m.atoms[1].z = rs[i];
        mvff_init_mol(&m, 0, NULL);
        mvff_solve_uft(&m, 2, 2, 1, 0, &r, NULL, NULL);
        e_rhf = mvff_run_rhf(&m, 2, NULL, NULL);
        printf("%7.3f  %12.6f  %12.2f  %6.3f  %+7.2f\n",
               rs[i], r.e_tot,
               (r.e_tot - e_at) * MVFF_HA_TO_KCAL,
               r.dip_mag,
               (e_rhf - e_at) * MVFF_HA_TO_KCAL);
        mvff_free_mol(&m);
        i = i + 1;
    }
}

int main(void) {
    printf("Iris Pure Unified Field Theory (D F = J) + MaxEnt MV-FF\n");
    printf("Diatomic Benchmark Suite (Zero Quantum Postulates)\n");
    run_bench_h2plus();
    run_bench_h2();
    run_bench_he2();
    run_bench_lih();
    return 0;
}
