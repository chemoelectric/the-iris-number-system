#ifndef MVFF_TYPES_H
#define MVFF_TYPES_H

#include <stddef.h>

#define MVFF_PI           3.14159265358979323846
#define MVFF_MAX_ATOMS    16
#define MVFF_MAX_BF       80
#define MVFF_MAX_PRIM     8
#define MVFF_HA_TO_KCAL   627.5094740631
#define MVFF_HA_TO_KELVIN 315775.0248
#define MVFF_HA_TO_CM1    219474.6313632
#define MVFF_KB_AU        3.1668115634556e-6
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
    double e_stat;
    double e_fluct;
    double e_tot;
    double dip[3];
    double dip_mag;
    int iters;
} MvffResult;

typedef struct {
    double temp_k;
    double z_part;
    double e_avg;
    double f_helm;
    double s_ent;
    double c_v;
    int n_states;
} MvffMaxEnt;

/* mvff_integrals.c: 3D Euclidean Gaussian calculus integrals */
void mvff_boys_table(int m_max, double t_val, double *out);
double mvff_eri_prim(
    double a, const double ca[3], const int la[3],
    double b, const double cb[3], const int lb[3],
    double c, const double cc[3], const int lc[3],
    double d, const double cd[3], const int ld[3]);
int mvff_count_bf(const MvffMol *mol, int add_diffuse);
void mvff_init_mol(MvffMol *mol, int add_diffuse,
                   const int *is_ghost);
void mvff_alloc_mol_clone(const MvffMol *base, MvffMol *dst);
void mvff_compute_qscr(const MvffMol *mol, double *q_scr);
void mvff_update_atom_shift(
    const MvffMol *base, const double *q_base,
    int atom_a, int axis, double delta, MvffMol *dst);
void mvff_free_mol(MvffMol *mol);
double mvff_nuc_rep(const MvffMol *mol);

/* mvff_scf.c: linear algebra, 3D grid, and external baselines */
void mvff_jacobi(int n, const double *a_in, double *w, double *v);
void mvff_build_xorth(int n, const double *s_mat, double *x_mat);
void mvff_solve_gen(int n, const double *f_mat, const double *x_mat,
                    double *w, double *c_mat);
void mvff_init_grid(const MvffMol *mol, MvffGrid *grid);
void mvff_free_grid(MvffGrid *grid);
double mvff_run_rhf(const MvffMol *mol, int n_occ, double *c_out,
                    double *w_out);
double mvff_run_rks_lda(const MvffMol *mol, const MvffGrid *grid,
                        int n_occ);

/* mvff_uft.c: Pure Unified Field Theory (D F = J) + MaxEnt MV-FF */
void mvff_solve_uft(
    const MvffMol *mol, int n_up, int n_dn,
    int break_sym, int force_paired,
    MvffResult *res, double *c_up_out, double *c_dn_out);
void mvff_extract_unpaired(
    const MvffMol *mol, int n_up, int n_dn,
    const double *c_up, const double *c_dn,
    double *u_a, double *u_b);
double mvff_o2_magnetic_dss(
    const MvffMol *mol, const double *u_a, const double *u_b);
void mvff_compute_maxent(
    int n_states, const double *energies, double temp_k,
    MvffMaxEnt *out);

/* mvff_cube.c: Gaussian .cube export for density, ESP, and |E| */
int mvff_write_cubes(
    const MvffMol *mol, int n_up, int n_dn,
    const double *c_up, const double *c_dn, double e_tot,
    double step_bohr, double pad_bohr,
    const char *dens_path, const char *esp_path,
    const char *efield_path);

#endif
