#ifndef JB_LINALG_H
#define JB_LINALG_H

#include <stdint.h>

#define JB_MAX_N 256
#define JB_MAX_SCALES 10

typedef struct {
    uint64_t state;
    int has_spare;
    double spare;
} jb_rng;

void jb_rng_init(jb_rng *rng, uint64_t seed);
uint64_t jb_rng_next_u64(jb_rng *rng);
double jb_rng_uniform(jb_rng *rng);
double jb_rng_normal(jb_rng *rng);

int jb_cholesky(int n, const double *a, double *l);
double jb_logdet_chol(int n, const double *l);
void jb_solve_lower(int n, const double *l,
                    const double *b, double *x);
void jb_solve_upper_t(int n, const double *l,
                      const double *b, double *x);
void jb_solve_spd(int n, const double *l,
                  const double *b, double *x);

void jb_build_fgn_cov(int n, const double *coords,
                      double h_exp, double *c_mat);
int jb_sample_fgn(int n, const double *coords,
                  double h_exp, double sigma,
                  jb_rng *rng, double *out);

int jb_haar_scale_ss(int n, const double *data,
                     double *mean_out, double *ss_out,
                     int *nu_out);
int jb_sample_haar_cascade(int n, double h_exp, double sigma,
                           int break_scale, double rho_break,
                           jb_rng *rng, double *out);

void jb_thue_morse(int n, double *x_out);
void jb_alternating(int n, double *x_out);
void jb_blocked(int n, double *x_out);
void jb_random_balanced(int n, jb_rng *rng, double *x_out);

double jb_log_sum_exp(int n, const double *vals);
double jb_dot(int n, const double *a, const double *b);

#endif
