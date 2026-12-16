#ifndef MVFF_TYPES_H
#define MVFF_TYPES_H

#include <stddef.h>

#define MVFF_PI           3.14159265358979323846
#define MVFF_MAX_ATOMS    16
#define MVFF_MAX_BF       80
#define MVFF_MAX_PRIM     8
#define MVFF_MAX_ACT      8
#define MVFF_MAX_DET      400
#define MVFF_HA_TO_KCAL   627.5094740631
#define MVFF_HA_TO_CM1    219474.6313632
#define MVFF_DEBYE_PER_AU 2.541746473
#define MVFF_BOHR_PER_ANG 1.88972612462577
#define MVFF_C_AU         137.035999084
#define MVFF_GE           2.00231930436

typedef struct {
    int z_nuc;
    double x;
    double y;
    double z;
} MvffAtom;

typedef struct {
    int atom_idx;
    double ctr[3];
    int ang[3];
    int nprim;
    double expn[MVFF_MAX_PRIM];
    double coef[MVFF_MAX_PRIM];
} MvffBasis;

typedef struct {
    int natoms;
    MvffAtom atoms[MVFF_MAX_ATOMS];
    int nbf;
    MvffBasis bf[MVFF_MAX_BF];
    double *s_mat;
    double *t_mat;
    double *v_mat;
    double *h_mat;
    double *dx_mat;
    double *dy_mat;
    double *dz_mat;
    double *eri;
} MvffMol;

typedef struct {
    int npts;
    double *x;
    double *y;
    double *z;
    double *w;
    double *ao;
} MvffGrid;

typedef struct {
    int n_act;
    int n_a;
    int n_b;
    int na_str;
    int nb_str;
    int ndet;
    unsigned int a_str[64];
    unsigned int b_str[64];
    int a_idx[256];
    int b_idx[256];
} MvffCISpace;

typedef struct {
    double e_cas;
    double e_dyn;
    double e_tot;
    double s2_val;
    double dip[3];
    double dip_mag;
} MvffResult;

/* mvff_integrals.c */
double mvff_eri_prim(
    double a, const double ca[3], const int la[3],
    double b, const double cb[3], const int lb[3],
    double c, const double cc[3], const int lc[3],
    double d, const double cd[3], const int ld[3]);

void mvff_init_mol(MvffMol *mol, int add_diffuse,
                   const int *is_ghost);
void mvff_free_mol(MvffMol *mol);
double mvff_nuc_rep(const MvffMol *mol);

/* mvff_scf.c */
void mvff_jacobi(int n, const double *a_in, double *w, double *v);
void mvff_build_xorth(int n, const double *s_mat, double *x_mat);
void mvff_solve_gen(int n, const double *f_mat, const double *x_mat,
                    double *w, double *c_mat);
void mvff_build_fock(const MvffMol *mol, const double *p_mat,
                     double *f_mat);
double mvff_run_rhf(const MvffMol *mol, int n_occ, double *c_out,
                    double *w_out);
double mvff_run_rhf_frac(const MvffMol *mol, int n_doub, int n_half,
                         double *c_out);
void mvff_init_grid(const MvffMol *mol, MvffGrid *grid);
void mvff_free_grid(MvffGrid *grid);
double mvff_run_rks_lda(const MvffMol *mol, const MvffGrid *grid,
                        int n_occ);
void mvff_boys_localize(const MvffMol *mol, double *c_mat,
                        int start, int end);
void mvff_order_valence_virt(const MvffMol *mol, double *c_mat,
                             int v_start);
void mvff_select_valence_active(const MvffMol *mol, double *c_mat,
                                int n_core, int n_occ,
                                int n_act_occ, int n_act_virt,
                                int do_loc);

/* mvff_cluster.c */
void mvff_run_cluster(
    const MvffMol *mol, int n_frozen, int n_closed, int n_act,
    int n_a, int n_b, double spin_pen, double target_s2,
    const double *c_init, MvffResult *res, double *c_opt_out);
double mvff_o2_magnetic_dss(
    const MvffMol *mol, const double *u_a, const double *u_b);

#endif
