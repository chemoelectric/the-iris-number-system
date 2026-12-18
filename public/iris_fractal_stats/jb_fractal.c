#include "jb_fractal.h"

#include <math.h>
#include <stddef.h>

static double h_grid_val(int idx)
{
    double h_min;
    double step;

    h_min = 0.05;
    step = 0.90 / (double)(JB_H_GRID - 1);
    return h_min + (double)idx * step;
}

static double rho_grid_val(int idx)
{
    double lr_min;
    double lr_max;
    double frac;

    lr_min = log(1.5);
    lr_max = log(64.0);
    frac = (double)idx / (double)(JB_RHO_GRID - 1);
    return exp(lr_min + frac * (lr_max - lr_min));
}

static double haar_log_lik(int n_scales, int n_minus_1,
                           const double *ss, const int *nu,
                           double h_exp, int break_k,
                           double rho)
{
    int k;
    double alpha;
    double log_det;
    double w_sum;
    double scale_w;
    double term;
    double res;

    alpha = 2.0 * h_exp - 1.0;
    log_det = 0.0;
    w_sum = 0.0;
    k = 0;
    while (k < n_scales) {
        scale_w = pow(2.0, (double)k * alpha);
        log_det = log_det + (double)(k * nu[k]) * alpha * log(2.0);
        term = ss[k] / scale_w;
        if (k == break_k) {
            log_det = log_det + (double)nu[k] * log(rho);
            term = term / rho;
        }
        w_sum = w_sum + term;
        k = k + 1;
    }
    res = -0.5 * log_det - 0.5 * (double)n_minus_1 * log(w_sum);
    return res;
}

static void eval_break_scale(int n_scales, int n_minus_1,
                             const double *ss, const int *nu,
                             int bk, double *log_z_out,
                             double *rho_mean_out)
{
    double vals[JB_H_GRID * JB_RHO_GRID];
    double rhos[JB_H_GRID * JB_RHO_GRID];
    int g;
    int r;
    int idx;
    double h_val;
    double rho_val;
    double lse;
    double w_sum;
    double r_sum;
    double wt;

    idx = 0;
    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        r = 0;
        while (r < JB_RHO_GRID) {
            rho_val = rho_grid_val(r);
            vals[idx] = haar_log_lik(n_scales, n_minus_1, ss, nu,
                                     h_val, bk, rho_val);
            rhos[idx] = rho_val;
            idx = idx + 1;
            r = r + 1;
        }
        g = g + 1;
    }

    lse = jb_log_sum_exp(idx, vals);
    *log_z_out = lse - log((double)idx);

    w_sum = 0.0;
    r_sum = 0.0;
    g = 0;
    while (g < idx) {
        wt = exp(vals[g] - lse);
        w_sum = w_sum + wt;
        r_sum = r_sum + wt * rhos[g];
        g = g + 1;
    }
    *rho_mean_out = r_sum / w_sum;
}

void jb_multiscale_anova_bayes(int n, const double *data,
                               jb_anova_result *res)
{
    double ll_frac[JB_H_GRID];
    double mod_lp[JB_MAX_SCALES + 2];
    int n_scales;
    int n_m1;
    int k;
    int g;
    double h_val;
    double lse_f;
    double lse_m;
    double h_m1;
    double h_m2;
    double p_g;
    double p_break_prior;

    n_scales = jb_haar_scale_ss(n, data, &res->mean_val,
                                res->ss, res->nu);
    res->n_scales = n_scales;
    n_m1 = n - 1;

    k = 0;
    while (k < n_scales) {
        res->ms[k] = res->ss[k] / (double)res->nu[k];
        if (k == 0) {
            res->classical_vc[k] = res->ms[k];
        } else {
            res->classical_vc[k] =
                0.5 * (res->ms[k] - res->ms[k - 1]);
        }
        k = k + 1;
    }

    res->log_z_white = haar_log_lik(n_scales, n_m1, res->ss,
                                    res->nu, 0.5, -1, 1.0);

    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        ll_frac[g] = haar_log_lik(n_scales, n_m1, res->ss,
                                  res->nu, h_val, -1, 1.0);
        g = g + 1;
    }

    lse_f = jb_log_sum_exp(JB_H_GRID, ll_frac);
    res->log_z_fractal = lse_f - log((double)JB_H_GRID);

    h_m1 = 0.0;
    h_m2 = 0.0;
    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        p_g = exp(ll_frac[g] - lse_f);
        h_m1 = h_m1 + p_g * h_val;
        h_m2 = h_m2 + p_g * h_val * h_val;
        g = g + 1;
    }
    res->h_mean = h_m1;
    res->h_sd = sqrt(fmax(0.0, h_m2 - h_m1 * h_m1));

    k = 0;
    while (k < n_scales) {
        eval_break_scale(n_scales, n_m1, res->ss, res->nu, k,
                         &res->log_z_break[k],
                         &res->break_rho_mean[k]);
        k = k + 1;
    }

    p_break_prior = log(1.0 / (3.0 * (double)n_scales));
    mod_lp[0] = log(1.0 / 3.0) + res->log_z_white;
    mod_lp[1] = log(1.0 / 3.0) + res->log_z_fractal;
    k = 0;
    while (k < n_scales) {
        mod_lp[2 + k] = p_break_prior + res->log_z_break[k];
        k = k + 1;
    }

    lse_m = jb_log_sum_exp(n_scales + 2, mod_lp);
    res->post_white = exp(mod_lp[0] - lse_m);
    res->post_fractal = exp(mod_lp[1] - lse_m);
    k = 0;
    while (k < n_scales) {
        res->post_break[k] = exp(mod_lp[2 + k] - lse_m);
        k = k + 1;
    }
}

typedef struct {
    double log_w_m1;
    double log_z0;
    double log_z1;
    double beta_hat;
    double t_scale;
} grid_point_eval;

static void eval_treat_at_h(int n, const double *coords,
                            const double *x_treat,
                            const double *data,
                            double h_exp, double prior_delta,
                            grid_point_eval *out)
{
    double c_mat[JB_MAX_N * JB_MAX_N];
    double l_mat[JB_MAX_N * JB_MAX_N];
    double ones[JB_MAX_N];
    double cinv_1[JB_MAX_N];
    double cinv_x[JB_MAX_N];
    double cinv_d[JB_MAX_N];
    int i;
    double logdet_c;
    double a00;
    double a01;
    double a11;
    double b0;
    double b1;
    double qd;
    double sxx;
    double sxd;
    double r0;
    double r1;
    double inv_d2;
    double m11;
    double r1_d;
    double ockham;

    i = 0;
    while (i < n) {
        ones[i] = 1.0;
        i = i + 1;
    }

    jb_build_fgn_cov(n, coords, h_exp, c_mat);
    jb_cholesky(n, c_mat, l_mat);
    logdet_c = jb_logdet_chol(n, l_mat);

    jb_solve_spd(n, l_mat, ones, cinv_1);
    jb_solve_spd(n, l_mat, x_treat, cinv_x);
    jb_solve_spd(n, l_mat, data, cinv_d);

    a00 = jb_dot(n, ones, cinv_1);
    a01 = jb_dot(n, ones, cinv_x);
    a11 = jb_dot(n, x_treat, cinv_x);
    b0 = jb_dot(n, ones, cinv_d);
    b1 = jb_dot(n, x_treat, cinv_d);
    qd = jb_dot(n, data, cinv_d);

    sxx = a11 - (a01 * a01) / a00;
    sxd = b1 - (a01 * b0) / a00;
    r0 = fmax(1.0e-15, qd - (b0 * b0) / a00);
    r1 = fmax(1.0e-15, r0 - (sxd * sxd) / sxx);

    inv_d2 = 1.0 / (prior_delta * prior_delta);
    m11 = sxx + inv_d2;
    r1_d = fmax(1.0e-15, r0 - (sxd * sxd) / m11);
    ockham = -log(prior_delta) - 0.5 * log(m11);

    out->log_w_m1 = -0.5 * logdet_c - 0.5 * log(a00 * sxx)
                    - 0.5 * (double)(n - 2) * log(r1);
    out->log_z0 = -0.5 * logdet_c - 0.5 * log(a00)
                  - 0.5 * (double)(n - 1) * log(r0);
    out->log_z1 = -0.5 * logdet_c - 0.5 * log(a00) + ockham
                  - 0.5 * (double)(n - 1) * log(r1_d);
    out->beta_hat = sxd / sxx;
    out->t_scale = sqrt(r1 / ((double)(n - 2) * sxx));
}

static double student_t_pdf(double x, double mu,
                            double sc, double nu)
{
    double z;
    double log_c;
    double val;

    z = (x - mu) / sc;
    log_c = lgamma(0.5 * (nu + 1.0)) - lgamma(0.5 * nu)
            - 0.5 * log(nu * 3.14159265358979323846) - log(sc);
    val = exp(log_c - 0.5 * (nu + 1.0) * log(1.0 + (z * z) / nu));
    return val;
}

static void mixture_t_ci95(int n_comp, const double *weights,
                           const double *means,
                           const double *scales,
                           double nu, double center,
                           double spread,
                           double *lo_out, double *hi_out)
{
    int n_pts;
    int i;
    int g;
    double x_min;
    double x_max;
    double dx;
    double x;
    double p_val;
    double total;
    double cdf;
    double lo_val;
    double hi_val;
    int got_lo;
    int got_hi;
    double pdf_arr[401];

    n_pts = 401;
    x_min = center - 6.0 * spread;
    x_max = center + 6.0 * spread;
    dx = (x_max - x_min) / (double)(n_pts - 1);

    total = 0.0;
    i = 0;
    while (i < n_pts) {
        x = x_min + (double)i * dx;
        p_val = 0.0;
        g = 0;
        while (g < n_comp) {
            p_val = p_val + weights[g]
                    * student_t_pdf(x, means[g], scales[g], nu);
            g = g + 1;
        }
        pdf_arr[i] = p_val;
        total = total + p_val;
        i = i + 1;
    }

    cdf = 0.0;
    lo_val = x_min;
    hi_val = x_max;
    got_lo = 0;
    got_hi = 0;
    i = 0;
    while (i < n_pts) {
        x = x_min + (double)i * dx;
        cdf = cdf + pdf_arr[i] / total;
        if (got_lo == 0 && cdf >= 0.025) {
            lo_val = x;
            got_lo = 1;
        }
        if (got_hi == 0 && cdf >= 0.975) {
            hi_val = x;
            got_hi = 1;
        }
        i = i + 1;
    }

    *lo_out = lo_val;
    *hi_out = hi_val;
}

void jb_treatment_infer(int n, const double *coords,
                        const double *x_treat,
                        const double *data,
                        double prior_delta,
                        jb_treat_result *res)
{
    grid_point_eval ev[JB_H_GRID];
    grid_point_eval ev_w;
    double lw[JB_H_GRID];
    double lz0[JB_H_GRID];
    double lz1[JB_H_GRID];
    double wt[JB_H_GRID];
    double b_mu[JB_H_GRID];
    double b_sc[JB_H_GRID];
    double w_one[1];
    double m_one[1];
    double s_one[1];
    int g;
    double h_val;
    double lse_w;
    double lse_z0;
    double lse_z1;
    double h_m1;
    double h_m2;
    double b_m1;
    double b_var;
    double nu;
    double diff;
    double cond_v;

    nu = (double)(n - 2);
    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        eval_treat_at_h(n, coords, x_treat, data,
                        h_val, prior_delta, &ev[g]);
        lw[g] = ev[g].log_w_m1;
        lz0[g] = ev[g].log_z0;
        lz1[g] = ev[g].log_z1;
        g = g + 1;
    }

    lse_w = jb_log_sum_exp(JB_H_GRID, lw);
    lse_z0 = jb_log_sum_exp(JB_H_GRID, lz0);
    lse_z1 = jb_log_sum_exp(JB_H_GRID, lz1);

    h_m1 = 0.0;
    h_m2 = 0.0;
    b_m1 = 0.0;
    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        wt[g] = exp(lw[g] - lse_w);
        b_mu[g] = ev[g].beta_hat;
        b_sc[g] = ev[g].t_scale;
        h_m1 = h_m1 + wt[g] * h_val;
        h_m2 = h_m2 + wt[g] * h_val * h_val;
        b_m1 = b_m1 + wt[g] * ev[g].beta_hat;
        g = g + 1;
    }

    b_var = 0.0;
    g = 0;
    while (g < JB_H_GRID) {
        diff = ev[g].beta_hat - b_m1;
        cond_v = (nu / (nu - 2.0)) * ev[g].t_scale * ev[g].t_scale;
        b_var = b_var + wt[g] * (cond_v + diff * diff);
        g = g + 1;
    }

    res->h_mean = h_m1;
    res->h_sd = sqrt(fmax(0.0, h_m2 - h_m1 * h_m1));
    res->beta_mean = b_m1;
    res->beta_sd = sqrt(fmax(1.0e-12, b_var));
    res->log_bf_10 = lse_z1 - lse_z0;

    mixture_t_ci95(JB_H_GRID, wt, b_mu, b_sc, nu,
                   res->beta_mean, res->beta_sd,
                   &res->beta_ci_lo, &res->beta_ci_hi);

    eval_treat_at_h(n, coords, x_treat, data,
                    0.5, prior_delta, &ev_w);
    res->white_beta_mean = ev_w.beta_hat;
    res->white_beta_sd = sqrt(nu / (nu - 2.0)) * ev_w.t_scale;
    res->white_log_bf_10 = ev_w.log_z1 - ev_w.log_z0;

    w_one[0] = 1.0;
    m_one[0] = ev_w.beta_hat;
    s_one[0] = ev_w.t_scale;
    mixture_t_ci95(1, w_one, m_one, s_one, nu,
                   res->white_beta_mean, res->white_beta_sd,
                   &res->white_ci_lo, &res->white_ci_hi);
}

void jb_h_only_infer(int n, const double *coords,
                     const double *data,
                     double *h_mean_out, double *h_sd_out)
{
    double c_mat[JB_MAX_N * JB_MAX_N];
    double l_mat[JB_MAX_N * JB_MAX_N];
    double ones[JB_MAX_N];
    double cinv_1[JB_MAX_N];
    double cinv_d[JB_MAX_N];
    double lw[JB_H_GRID];
    int i;
    int g;
    double h_val;
    double logdet_c;
    double a00;
    double b0;
    double qd;
    double r0;
    double lse;
    double m1;
    double m2;
    double p_g;

    i = 0;
    while (i < n) {
        ones[i] = 1.0;
        i = i + 1;
    }

    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        jb_build_fgn_cov(n, coords, h_val, c_mat);
        jb_cholesky(n, c_mat, l_mat);
        logdet_c = jb_logdet_chol(n, l_mat);
        jb_solve_spd(n, l_mat, ones, cinv_1);
        jb_solve_spd(n, l_mat, data, cinv_d);
        a00 = jb_dot(n, ones, cinv_1);
        b0 = jb_dot(n, ones, cinv_d);
        qd = jb_dot(n, data, cinv_d);
        r0 = fmax(1.0e-15, qd - (b0 * b0) / a00);
        lw[g] = -0.5 * logdet_c - 0.5 * log(a00)
                - 0.5 * (double)(n - 1) * log(r0);
        g = g + 1;
    }

    lse = jb_log_sum_exp(JB_H_GRID, lw);
    m1 = 0.0;
    m2 = 0.0;
    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        p_g = exp(lw[g] - lse);
        m1 = m1 + p_g * h_val;
        m2 = m2 + p_g * h_val * h_val;
        g = g + 1;
    }
    *h_mean_out = m1;
    *h_sd_out = sqrt(fmax(0.0, m2 - m1 * m1));
}

double jb_design_sxx(int n, const double *coords,
                     const double *x_treat, double h_exp)
{
    double c_mat[JB_MAX_N * JB_MAX_N];
    double l_mat[JB_MAX_N * JB_MAX_N];
    double ones[JB_MAX_N];
    double cinv_1[JB_MAX_N];
    double cinv_x[JB_MAX_N];
    int i;
    double a00;
    double a01;
    double a11;

    i = 0;
    while (i < n) {
        ones[i] = 1.0;
        i = i + 1;
    }
    jb_build_fgn_cov(n, coords, h_exp, c_mat);
    jb_cholesky(n, c_mat, l_mat);
    jb_solve_spd(n, l_mat, ones, cinv_1);
    jb_solve_spd(n, l_mat, x_treat, cinv_x);
    a00 = jb_dot(n, ones, cinv_1);
    a01 = jb_dot(n, ones, cinv_x);
    a11 = jb_dot(n, x_treat, cinv_x);
    return a11 - (a01 * a01) / a00;
}

static void build_ar1_cov(int n, const double *coords,
                          double phi, double *c_mat)
{
    int i;
    int j;
    double lag;
    double val;

    i = 0;
    while (i < n) {
        j = 0;
        while (j <= i) {
            lag = fabs(coords[i] - coords[j]);
            val = (lag > 0.0) ? pow(phi, lag) : 1.0;
            c_mat[i * n + j] = val;
            c_mat[j * n + i] = val;
            j = j + 1;
        }
        i = i + 1;
    }
}

static double h0_log_evidence_cov(int n, const double *c_mat,
                                  const double *data)
{
    double l_mat[JB_MAX_N * JB_MAX_N];
    double ones[JB_MAX_N];
    double cinv_1[JB_MAX_N];
    double cinv_d[JB_MAX_N];
    int i;
    double logdet_c;
    double a00;
    double b0;
    double qd;
    double r0;
    double val;

    i = 0;
    while (i < n) {
        ones[i] = 1.0;
        i = i + 1;
    }
    jb_cholesky(n, c_mat, l_mat);
    logdet_c = jb_logdet_chol(n, l_mat);
    jb_solve_spd(n, l_mat, ones, cinv_1);
    jb_solve_spd(n, l_mat, data, cinv_d);
    a00 = jb_dot(n, ones, cinv_1);
    b0 = jb_dot(n, ones, cinv_d);
    qd = jb_dot(n, data, cinv_d);
    r0 = fmax(1.0e-15, qd - (b0 * b0) / a00);
    val = -0.5 * logdet_c - 0.5 * log(a00)
          - 0.5 * (double)(n - 1) * log(r0);
    return val;
}

double jb_fgn_vs_ar1_logbf(int n, const double *coords,
                           const double *data)
{
    double c_mat[JB_MAX_N * JB_MAX_N];
    double lf[JB_H_GRID];
    double la[JB_H_GRID];
    int g;
    double h_val;
    double phi_val;
    double log_zf;
    double log_za;

    g = 0;
    while (g < JB_H_GRID) {
        h_val = h_grid_val(g);
        jb_build_fgn_cov(n, coords, h_val, c_mat);
        lf[g] = h0_log_evidence_cov(n, c_mat, data);

        phi_val = 0.02 + 0.94 * ((double)g
                  / (double)(JB_H_GRID - 1));
        build_ar1_cov(n, coords, phi_val, c_mat);
        la[g] = h0_log_evidence_cov(n, c_mat, data);
        g = g + 1;
    }

    log_zf = jb_log_sum_exp(JB_H_GRID, lf) - log((double)JB_H_GRID);
    log_za = jb_log_sum_exp(JB_H_GRID, la) - log((double)JB_H_GRID);
    return log_zf - log_za;
}
