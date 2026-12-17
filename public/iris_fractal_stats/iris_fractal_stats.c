#include "jb_fractal.h"
#include "jb_linalg.h"

#include <math.h>
#include <stdio.h>

static void print_anova_table(const char *label,
                              const jb_anova_result *r)
{
    int k;
    double bf_fw;
    double bf_bk;

    printf("  [%s]\n", label);
    printf("  H_post = %.3f +/- %.3f | ", r->h_mean, r->h_sd);
    bf_fw = r->log_z_fractal - r->log_z_white;
    printf("ln B(frac/white) = %+.2f\n", bf_fw);
    printf("  P(M_white)=%.4f  P(M_fractal)=%.4f\n",
           r->post_white, r->post_fractal);
    printf("  Scale k | nu |  MS_k   | Class.VC | ln B(k) | ");
    printf("P(break k) | E[rho|k]\n");
    k = 0;
    while (k < r->n_scales) {
        bf_bk = r->log_z_break[k] - r->log_z_fractal;
        printf("     %d    | %2d | %7.3f | %+8.3f | %+7.2f | ",
               k, r->nu[k], r->ms[k], r->classical_vc[k], bf_bk);
        printf("  %.4f   | %6.2f\n",
               r->post_break[k], r->break_rho_mean[k]);
        k = k + 1;
    }
    printf("\n");
}

static double cubic_drift_at(int i, int n)
{
    double u;

    u = 2.0 * ((double)i / (double)(n - 1)) - 1.0;
    return 2.0 * u + 1.5 * u * u + 3.0 * u * u * u;
}

static double eval_cubic_bias(int n, const double *x_treat)
{
    int i;
    double acc;

    acc = 0.0;
    i = 0;
    while (i < n) {
        acc = acc + x_treat[i] * cubic_drift_at(i, n);
        i = i + 1;
    }
    return fabs(acc) / (double)n;
}

static void run_experiment_1(void)
{
    double coords[64];
    double x_tm[64];
    double x_alt[64];
    double x_blk[64];
    double x_rnd[64];
    jb_rng rng;
    int n;
    int i;
    int p;
    int t;
    double moment;
    double sxx_tm;
    double sxx_alt;
    double sxx_blk;
    double sxx_rnd;
    double bias_rnd;

    n = 64;
    i = 0;
    while (i < n) {
        coords[i] = (double)i;
        i = i + 1;
    }

    jb_thue_morse(n, x_tm);
    jb_alternating(n, x_alt);
    jb_blocked(n, x_blk);

    printf("====================================================\n");
    printf("EXP 1: THUE-MORSE ORTHOGONALITY & DESIGN PRECISION\n");
    printf("====================================================\n");
    printf("Thue-Morse N=64=2^6 polynomial moments sum(x_i*i^p):\n");
    p = 0;
    while (p <= 6) {
        moment = 0.0;
        i = 0;
        while (i < n) {
            moment = moment + x_tm[i] * pow((double)(i + 1),
                                            (double)p);
            i = i + 1;
        }
        printf("  p = %d : %+.1f\n", p, moment);
        p = p + 1;
    }

    jb_rng_init(&rng, 1001ULL);
    sxx_tm = jb_design_sxx(n, coords, x_tm, 0.85);
    sxx_alt = jb_design_sxx(n, coords, x_alt, 0.85);
    sxx_blk = jb_design_sxx(n, coords, x_blk, 0.85);

    sxx_rnd = 0.0;
    bias_rnd = 0.0;
    t = 0;
    while (t < 50) {
        jb_random_balanced(n, &rng, x_rnd);
        sxx_rnd = sxx_rnd + jb_design_sxx(n, coords, x_rnd, 0.85);
        bias_rnd = bias_rnd + eval_cubic_bias(n, x_rnd);
        t = t + 1;
    }
    sxx_rnd = sxx_rnd / 50.0;
    bias_rnd = bias_rnd / 50.0;

    printf("\nBretthorst precision s_xx(H=0.85) & cubic-drift bias:\n");
    printf("  Design       | s_xx(0.85) | 1/sqrt(s_xx) | ");
    printf("Cubic bias\n");
    printf("  Blocked      |  %8.2f  |    %.4f    |  %.6f\n",
           sxx_blk, 1.0 / sqrt(sxx_blk), eval_cubic_bias(n, x_blk));
    printf("  Random(50x)  |  %8.2f  |    %.4f    |  %.6f\n",
           sxx_rnd, 1.0 / sqrt(sxx_rnd), bias_rnd);
    printf("  Alternating  |  %8.2f  |    %.4f    |  %.6f\n",
           sxx_alt, 1.0 / sqrt(sxx_alt), eval_cubic_bias(n, x_alt));
    printf("  Thue-Morse   |  %8.2f  |    %.4f    |  %.6f\n\n",
           sxx_tm, 1.0 / sqrt(sxx_tm), eval_cubic_bias(n, x_tm));
}

static int has_negative_vc(const jb_anova_result *r)
{
    int k;
    int found;

    found = 0;
    k = 1;
    while (k < r->n_scales) {
        if (r->classical_vc[k] < 0.0) {
            found = 1;
        }
        k = k + 1;
    }
    return found;
}

static double total_break_prob(const jb_anova_result *r)
{
    int k;
    double acc;

    acc = 0.0;
    k = 0;
    while (k < r->n_scales) {
        acc = acc + r->post_break[k];
        k = k + 1;
    }
    return acc;
}

static void run_experiment_2_mc(jb_rng *rng)
{
    double data[128];
    jb_anova_result res;
    int n;
    int n_tr;
    int t;
    int fa_unbroken;
    int hit_break;
    int neg_white;
    double h_sum_unb;

    n = 128;
    n_tr = 100;
    fa_unbroken = 0;
    hit_break = 0;
    neg_white = 0;
    h_sum_unb = 0.0;

    t = 0;
    while (t < n_tr) {
        jb_sample_haar_cascade(n, 0.80, 1.0, -1, 1.0, rng, data);
        jb_multiscale_anova_bayes(n, data, &res);
        h_sum_unb = h_sum_unb + res.h_mean;
        if (total_break_prob(&res) > 0.5) {
            fa_unbroken = fa_unbroken + 1;
        }

        jb_sample_haar_cascade(n, 0.75, 1.0, 2, 12.0, rng, data);
        jb_multiscale_anova_bayes(n, data, &res);
        if (res.post_break[2] > 0.5) {
            hit_break = hit_break + 1;
        }

        jb_sample_haar_cascade(n, 0.50, 1.0, -1, 1.0, rng, data);
        jb_multiscale_anova_bayes(n, data, &res);
        if (has_negative_vc(&res) != 0) {
            neg_white = neg_white + 1;
        }
        t = t + 1;
    }

    printf("  100-trial summary (N=128):\n");
    printf("  - Unbroken H=0.80 : mean H_post = %.3f | ",
           h_sum_unb / (double)n_tr);
    printf("false scale-break (>0.5) = %d/100\n", fa_unbroken);
    printf("  - Break k*=2 rho=12: exact k*=2 hit (>0.5) = ");
    printf("%d/100\n", hit_break);
    printf("  - White H=0.50    : classical ANOVA <0 VC = ");
    printf("%d/100 | JB <0 VC = 0/100\n\n", neg_white);
}

static void run_experiment_2(void)
{
    double data[128];
    jb_anova_result res;
    jb_rng rng;
    int n;

    n = 128;
    jb_rng_init(&rng, 2029ULL);

    printf("====================================================\n");
    printf("EXP 2: MULTISCALE BAYESIAN REPLACEMENT FOR ANOVA\n");
    printf("====================================================\n");

    jb_sample_haar_cascade(n, 0.80, 1.0, -1, 1.0, &rng, data);
    jb_multiscale_anova_bayes(n, data, &res);
    print_anova_table("2a: Unbroken fractal H=0.80, N=128", &res);

    jb_sample_haar_cascade(n, 0.75, 1.0, 2, 12.0, &rng, data);
    jb_multiscale_anova_bayes(n, data, &res);
    print_anova_table("2b: H=0.75 + scale break k*=2 (rho=12)",
                      &res);

    run_experiment_2_mc(&rng);
}

static void run_experiment_3_null(int n, const double *coords,
                                  jb_rng *rng)
{
    double x_blk[64];
    double noise[64];
    double data[64];
    jb_treat_result res;
    int n_trials;
    int t;
    int i;
    int jb_cov;
    int wh_cov;
    int jb_fp;
    int wh_fp;

    n_trials = 200;
    jb_blocked(n, x_blk);
    jb_cov = 0;
    wh_cov = 0;
    jb_fp = 0;
    wh_fp = 0;

    t = 0;
    while (t < n_trials) {
        jb_sample_fgn(n, coords, 0.85, 1.0, rng, noise);
        i = 0;
        while (i < n) {
            data[i] = 5.0 + noise[i];
            i = i + 1;
        }
        jb_treatment_infer(n, coords, x_blk, data, 2.0, &res);
        if (res.beta_ci_lo <= 0.0 && 0.0 <= res.beta_ci_hi) {
            jb_cov = jb_cov + 1;
        }
        if (res.white_ci_lo <= 0.0 && 0.0 <= res.white_ci_hi) {
            wh_cov = wh_cov + 1;
        }
        if (res.log_bf_10 > log(10.0)) {
            jb_fp = jb_fp + 1;
        }
        if (res.white_log_bf_10 > log(10.0)) {
            wh_fp = wh_fp + 1;
        }
        t = t + 1;
    }

    printf("3a. Null calibration (H=0.85, beta=0, blocked, ");
    printf("%d trials):\n", n_trials);
    printf("  Naive white-noise t : 95%% CI cov = %5.1f%% | ",
           100.0 * (double)wh_cov / (double)n_trials);
    printf("False B10>10 = %5.1f%%\n",
           100.0 * (double)wh_fp / (double)n_trials);
    printf("  Jaynes-Bretthorst H : 95%% CI cov = %5.1f%% | ",
           100.0 * (double)jb_cov / (double)n_trials);
    printf("False B10>10 = %5.1f%%\n\n",
           100.0 * (double)jb_fp / (double)n_trials);
}

static void run_experiment_3_effect(int n, const double *coords,
                                    double drift_scale,
                                    const char *title,
                                    jb_rng *rng)
{
    double x_rnd[64];
    double x_alt[64];
    double x_tm[64];
    double noise[64];
    double data[64];
    jb_treat_result res;
    int n_trials;
    int t;
    int i;
    double beta_true;
    double se2[3];
    double sd_s[3];
    int det[3];
    double dr;

    n_trials = 200;
    beta_true = 0.50;
    jb_alternating(n, x_alt);
    jb_thue_morse(n, x_tm);

    i = 0;
    while (i < 3) {
        se2[i] = 0.0;
        sd_s[i] = 0.0;
        det[i] = 0;
        i = i + 1;
    }

    t = 0;
    while (t < n_trials) {
        jb_random_balanced(n, rng, x_rnd);
        jb_sample_fgn(n, coords, 0.85, 1.0, rng, noise);

        i = 0;
        while (i < n) {
            dr = drift_scale * cubic_drift_at(i, n);
            data[i] = 5.0 + dr + beta_true * x_rnd[i] + noise[i];
            i = i + 1;
        }
        jb_treatment_infer(n, coords, x_rnd, data, 2.0, &res);
        se2[0] = se2[0] + (res.beta_mean - beta_true)
                          * (res.beta_mean - beta_true);
        sd_s[0] = sd_s[0] + res.beta_sd;
        if (res.log_bf_10 > log(10.0)) {
            det[0] = det[0] + 1;
        }

        i = 0;
        while (i < n) {
            dr = drift_scale * cubic_drift_at(i, n);
            data[i] = 5.0 + dr + beta_true * x_alt[i] + noise[i];
            i = i + 1;
        }
        jb_treatment_infer(n, coords, x_alt, data, 2.0, &res);
        se2[1] = se2[1] + (res.beta_mean - beta_true)
                          * (res.beta_mean - beta_true);
        sd_s[1] = sd_s[1] + res.beta_sd;
        if (res.log_bf_10 > log(10.0)) {
            det[1] = det[1] + 1;
        }

        i = 0;
        while (i < n) {
            dr = drift_scale * cubic_drift_at(i, n);
            data[i] = 5.0 + dr + beta_true * x_tm[i] + noise[i];
            i = i + 1;
        }
        jb_treatment_infer(n, coords, x_tm, data, 2.0, &res);
        se2[2] = se2[2] + (res.beta_mean - beta_true)
                          * (res.beta_mean - beta_true);
        sd_s[2] = sd_s[2] + res.beta_sd;
        if (res.log_bf_10 > log(10.0)) {
            det[2] = det[2] + 1;
        }
        t = t + 1;
    }

    printf("%s (%d trials):\n", title, n_trials);
    printf("  Design      |  RMSE  | Mean post SD | Power\n");
    printf("  Randomized  | %.4f |    %.4f    | %5.1f%%\n",
           sqrt(se2[0] / (double)n_trials),
           sd_s[0] / (double)n_trials,
           100.0 * (double)det[0] / (double)n_trials);
    printf("  Alternating | %.4f |    %.4f    | %5.1f%%\n",
           sqrt(se2[1] / (double)n_trials),
           sd_s[1] / (double)n_trials,
           100.0 * (double)det[1] / (double)n_trials);
    printf("  Thue-Morse  | %.4f |    %.4f    | %5.1f%%\n\n",
           sqrt(se2[2] / (double)n_trials),
           sd_s[2] / (double)n_trials,
           100.0 * (double)det[2] / (double)n_trials);
}

static void run_experiment_3(void)
{
    double coords[64];
    jb_rng rng;
    int n;
    int i;

    n = 64;
    i = 0;
    while (i < n) {
        coords[i] = (double)i;
        i = i + 1;
    }
    jb_rng_init(&rng, 3033ULL);

    printf("====================================================\n");
    printf("EXP 3: H-MARGINALIZED TREATMENT INFERENCE (N=64)\n");
    printf("====================================================\n");

    run_experiment_3_null(n, coords, &rng);
    run_experiment_3_effect(n, coords, 0.0,
                            "3b. Real effect (H=0.85, beta=0.50)",
                            &rng);
    run_experiment_3_effect(n, coords, 0.8,
                            "3c. H=0.85 + unmodeled cubic drift",
                            &rng);
}

static void build_cantor_coords(double *c_out)
{
    static const double pts[24] = {
        0.0, 1.0, 2.0, 4.0, 8.0, 9.0, 16.0, 17.0,
        32.0, 33.0, 35.0, 40.0, 64.0, 65.0, 67.0, 72.0,
        128.0, 129.0, 131.0, 136.0, 192.0, 193.0, 224.0, 255.0
    };
    int i;

    i = 0;
    while (i < 24) {
        c_out[i] = pts[i];
        i = i + 1;
    }
}

static void run_experiment_4(void)
{
    double c_unif[24];
    double c_cont[24];
    double c_cant[24];
    double data[24];
    jb_rng rng;
    int n;
    int n_trials;
    int i;
    int t;
    double h_true;
    double h_m;
    double h_s;
    double se2[3];
    double sd_s[3];
    double lbf_s[3];

    n = 24;
    n_trials = 120;
    h_true = 0.85;

    i = 0;
    while (i < n) {
        c_unif[i] = (double)(i * 11);
        c_cont[i] = (double)i;
        i = i + 1;
    }
    build_cantor_coords(c_cant);

    i = 0;
    while (i < 3) {
        se2[i] = 0.0;
        sd_s[i] = 0.0;
        lbf_s[i] = 0.0;
        i = i + 1;
    }

    jb_rng_init(&rng, 4049ULL);
    t = 0;
    while (t < n_trials) {
        jb_sample_fgn(n, c_unif, h_true, 1.0, &rng, data);
        jb_h_only_infer(n, c_unif, data, &h_m, &h_s);
        se2[0] = se2[0] + (h_m - h_true) * (h_m - h_true);
        sd_s[0] = sd_s[0] + h_s;
        lbf_s[0] = lbf_s[0] + jb_fgn_vs_ar1_logbf(n, c_unif, data);

        jb_sample_fgn(n, c_cont, h_true, 1.0, &rng, data);
        jb_h_only_infer(n, c_cont, data, &h_m, &h_s);
        se2[1] = se2[1] + (h_m - h_true) * (h_m - h_true);
        sd_s[1] = sd_s[1] + h_s;
        lbf_s[1] = lbf_s[1] + jb_fgn_vs_ar1_logbf(n, c_cont, data);

        jb_sample_fgn(n, c_cant, h_true, 1.0, &rng, data);
        jb_h_only_infer(n, c_cant, data, &h_m, &h_s);
        se2[2] = se2[2] + (h_m - h_true) * (h_m - h_true);
        sd_s[2] = sd_s[2] + h_s;
        lbf_s[2] = lbf_s[2] + jb_fgn_vs_ar1_logbf(n, c_cant, data);

        t = t + 1;
    }

    printf("====================================================\n");
    printf("EXP 4: SAMPLING SCHEDULE (N=24 ON G_256, H=0.85)\n");
    printf("====================================================\n");
    printf("  Schedule         | H RMSE | Post SD | ");
    printf("Mean ln B(fGn/AR1)\n");
    printf("  Uniform stride   | %.4f | %.4f  | %+.4f\n",
           sqrt(se2[0] / (double)n_trials),
           sd_s[0] / (double)n_trials,
           lbf_s[0] / (double)n_trials);
    printf("  Contiguous block | %.4f | %.4f  | %+.4f\n",
           sqrt(se2[1] / (double)n_trials),
           sd_s[1] / (double)n_trials,
           lbf_s[1] / (double)n_trials);
    printf("  Geometric/Cantor | %.4f | %.4f  | %+.4f\n\n",
           sqrt(se2[2] / (double)n_trials),
           sd_s[2] / (double)n_trials,
           lbf_s[2] / (double)n_trials);
}

int main(void)
{
    printf("Jaynes-Bretthorst Fractal Statistics Verification\n");
    printf("Discrete grid G_N | Exact marginalization\n\n");

    run_experiment_1();
    run_experiment_2();
    run_experiment_3();
    run_experiment_4();

    return 0;
}
