#ifndef JB_FRACTAL_H
#define JB_FRACTAL_H

#include "jb_linalg.h"

#define JB_H_GRID 37
#define JB_RHO_GRID 25

typedef struct {
    int n_scales;
    double mean_val;
    double ss[JB_MAX_SCALES];
    int nu[JB_MAX_SCALES];
    double ms[JB_MAX_SCALES];
    double classical_vc[JB_MAX_SCALES];
    double log_z_white;
    double log_z_fractal;
    double log_z_break[JB_MAX_SCALES];
    double post_white;
    double post_fractal;
    double post_break[JB_MAX_SCALES];
    double h_mean;
    double h_sd;
    double break_rho_mean[JB_MAX_SCALES];
} jb_anova_result;

typedef struct {
    double h_mean;
    double h_sd;
    double beta_mean;
    double beta_sd;
    double beta_ci_lo;
    double beta_ci_hi;
    double log_bf_10;
    double white_beta_mean;
    double white_beta_sd;
    double white_ci_lo;
    double white_ci_hi;
    double white_log_bf_10;
} jb_treat_result;

void jb_multiscale_anova_bayes(int n, const double *data,
                               jb_anova_result *res);

void jb_treatment_infer(int n, const double *coords,
                        const double *x_treat,
                        const double *data,
                        double prior_delta,
                        jb_treat_result *res);

void jb_h_only_infer(int n, const double *coords,
                     const double *data,
                     double *h_mean_out, double *h_sd_out);

double jb_design_sxx(int n, const double *coords,
                     const double *x_treat, double h_exp);

double jb_fgn_vs_ar1_logbf(int n, const double *coords,
                           const double *data);

#endif
