#include "jb_linalg.h"

#include <math.h>

#define JB_PI 3.14159265358979323846

void jb_rng_init(jb_rng *rng, uint64_t seed)
{
    uint64_t s;
    s = seed;
    if (s == 0ULL) {
        s = 0x9e3779b97f4a7c15ULL;
    }
    rng->state = s;
    rng->has_spare = 0;
    rng->spare = 0.0;
}

uint64_t jb_rng_next_u64(jb_rng *rng)
{
    uint64_t x;
    x = rng->state;
    x = x ^ (x >> 12);
    x = x ^ (x << 25);
    x = x ^ (x >> 27);
    rng->state = x;
    return x * 0x2545f4914f6cdd1dULL;
}

double jb_rng_uniform(jb_rng *rng)
{
    uint64_t r;
    double u;
    r = jb_rng_next_u64(rng);
    r = r >> 11;
    u = (double)r * (1.0 / 9007199254740992.0);
    return u;
}

double jb_rng_normal(jb_rng *rng)
{
    double result;
    double u1;
    double u2;
    double rad;
    double theta;

    if (rng->has_spare != 0) {
        rng->has_spare = 0;
        result = rng->spare;
    } else {
        u1 = jb_rng_uniform(rng);
        while (u1 <= 1.0e-15) {
            u1 = jb_rng_uniform(rng);
        }
        u2 = jb_rng_uniform(rng);
        rad = sqrt(-2.0 * log(u1));
        theta = 2.0 * JB_PI * u2;
        rng->spare = rad * sin(theta);
        rng->has_spare = 1;
        result = rad * cos(theta);
    }
    return result;
}

int jb_cholesky(int n, const double *a, double *l)
{
    int ok;
    int i;
    int j;
    int k;
    double sum;
    double diag;

    ok = 1;
    i = 0;
    while (i < n * n) {
        l[i] = 0.0;
        i = i + 1;
    }

    i = 0;
    while (i < n && ok != 0) {
        j = 0;
        while (j <= i && ok != 0) {
            sum = a[i * n + j];
            k = 0;
            while (k < j) {
                sum = sum - l[i * n + k] * l[j * n + k];
                k = k + 1;
            }
            if (i == j) {
                if (sum <= 1.0e-14) {
                    ok = 0;
                } else {
                    diag = sqrt(sum);
                    l[i * n + j] = diag;
                }
            } else {
                l[i * n + j] = sum / l[j * n + j];
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return ok;
}

double jb_logdet_chol(int n, const double *l)
{
    int i;
    double acc;

    acc = 0.0;
    i = 0;
    while (i < n) {
        acc = acc + 2.0 * log(l[i * n + i]);
        i = i + 1;
    }
    return acc;
}

void jb_solve_lower(int n, const double *l,
                    const double *b, double *x)
{
    int i;
    int j;
    double sum;

    i = 0;
    while (i < n) {
        sum = b[i];
        j = 0;
        while (j < i) {
            sum = sum - l[i * n + j] * x[j];
            j = j + 1;
        }
        x[i] = sum / l[i * n + i];
        i = i + 1;
    }
}

void jb_solve_upper_t(int n, const double *l,
                      const double *b, double *x)
{
    int i;
    int j;
    double sum;

    i = n - 1;
    while (i >= 0) {
        sum = b[i];
        j = i + 1;
        while (j < n) {
            sum = sum - l[j * n + i] * x[j];
            j = j + 1;
        }
        x[i] = sum / l[i * n + i];
        i = i - 1;
    }
}

void jb_solve_spd(int n, const double *l,
                  const double *b, double *x)
{
    double tmp[JB_MAX_N];

    jb_solve_lower(n, l, b, tmp);
    jb_solve_upper_t(n, l, tmp, x);
}

static double fgn_cov_lag(double lag, double h_exp)
{
    double two_h;
    double d_plus;
    double d_zero;
    double d_minus;
    double p_plus;
    double p_zero;
    double p_minus;
    double val;

    two_h = 2.0 * h_exp;
    d_plus = fabs(lag + 1.0);
    d_zero = fabs(lag);
    d_minus = fabs(lag - 1.0);

    p_plus = (d_plus > 0.0) ? pow(d_plus, two_h) : 0.0;
    p_zero = (d_zero > 0.0) ? pow(d_zero, two_h) : 0.0;
    p_minus = (d_minus > 0.0) ? pow(d_minus, two_h) : 0.0;

    val = 0.5 * (p_plus - 2.0 * p_zero + p_minus);
    return val;
}

void jb_build_fgn_cov(int n, const double *coords,
                      double h_exp, double *c_mat)
{
    int i;
    int j;
    double lag;
    double val;

    i = 0;
    while (i < n) {
        j = 0;
        while (j <= i) {
            lag = coords[i] - coords[j];
            val = fgn_cov_lag(lag, h_exp);
            c_mat[i * n + j] = val;
            c_mat[j * n + i] = val;
            j = j + 1;
        }
        i = i + 1;
    }
}

int jb_sample_fgn(int n, const double *coords,
                  double h_exp, double sigma,
                  jb_rng *rng, double *out)
{
    double c_mat[JB_MAX_N * JB_MAX_N];
    double l_mat[JB_MAX_N * JB_MAX_N];
    double z_vec[JB_MAX_N];
    int ok;
    int i;
    int j;
    double sum;

    jb_build_fgn_cov(n, coords, h_exp, c_mat);
    ok = jb_cholesky(n, c_mat, l_mat);
    if (ok != 0) {
        i = 0;
        while (i < n) {
            z_vec[i] = jb_rng_normal(rng);
            i = i + 1;
        }
        i = 0;
        while (i < n) {
            sum = 0.0;
            j = 0;
            while (j <= i) {
                sum = sum + l_mat[i * n + j] * z_vec[j];
                j = j + 1;
            }
            out[i] = sigma * sum;
            i = i + 1;
        }
    }
    return ok;
}

int jb_haar_scale_ss(int n, const double *data,
                     double *mean_out, double *ss_out,
                     int *nu_out)
{
    double cur[JB_MAX_N];
    double nxt[JB_MAX_N];
    double inv_s2;
    double avg;
    double diff;
    double ss;
    int len;
    int half;
    int k;
    int i;

    inv_s2 = 1.0 / sqrt(2.0);
    i = 0;
    while (i < n) {
        cur[i] = data[i];
        i = i + 1;
    }

    len = n;
    k = 0;
    while (len > 1) {
        half = len / 2;
        ss = 0.0;
        i = 0;
        while (i < half) {
            avg = (cur[2 * i] + cur[2 * i + 1]) * inv_s2;
            diff = (cur[2 * i] - cur[2 * i + 1]) * inv_s2;
            nxt[i] = avg;
            ss = ss + diff * diff;
            i = i + 1;
        }
        ss_out[k] = ss;
        nu_out[k] = half;
        i = 0;
        while (i < half) {
            cur[i] = nxt[i];
            i = i + 1;
        }
        len = half;
        k = k + 1;
    }

    *mean_out = cur[0] / sqrt((double)n);
    return k;
}

int jb_sample_haar_cascade(int n, double h_exp, double sigma,
                           int break_scale, double rho_break,
                           jb_rng *rng, double *out)
{
    double coeffs[JB_MAX_N];
    double tmp[JB_MAX_N];
    double inv_s2;
    double var_k;
    double sd_k;
    int n_scales;
    int len;
    int half;
    int k;
    int i;
    int offset;

    inv_s2 = 1.0 / sqrt(2.0);
    n_scales = 0;
    len = n;
    while (len > 1) {
        len = len / 2;
        n_scales = n_scales + 1;
    }

    coeffs[0] = 0.0;
    k = n_scales - 1;
    offset = 1;
    while (k >= 0) {
        half = offset;
        var_k = sigma * sigma
                * pow(2.0, (double)k * (2.0 * h_exp - 1.0));
        if (k == break_scale) {
            var_k = var_k * rho_break;
        }
        sd_k = sqrt(var_k);
        i = 0;
        while (i < half) {
            coeffs[offset + i] = sd_k * jb_rng_normal(rng);
            i = i + 1;
        }
        offset = offset * 2;
        k = k - 1;
    }

    len = 1;
    while (len < n) {
        i = 0;
        while (i < len) {
            tmp[2 * i] = (coeffs[i] + coeffs[len + i]) * inv_s2;
            tmp[2 * i + 1] = (coeffs[i] - coeffs[len + i]) * inv_s2;
            i = i + 1;
        }
        i = 0;
        while (i < 2 * len) {
            coeffs[i] = tmp[i];
            i = i + 1;
        }
        len = len * 2;
    }

    i = 0;
    while (i < n) {
        out[i] = coeffs[i];
        i = i + 1;
    }
    return n_scales;
}

static int parity_u32(int v)
{
    int p;
    int x;

    p = 0;
    x = v;
    while (x > 0) {
        p = p ^ (x & 1);
        x = x >> 1;
    }
    return p;
}

void jb_thue_morse(int n, double *x_out)
{
    int i;
    int p;

    i = 0;
    while (i < n) {
        p = parity_u32(i);
        x_out[i] = (p == 0) ? -1.0 : 1.0;
        i = i + 1;
    }
}

void jb_alternating(int n, double *x_out)
{
    int i;

    i = 0;
    while (i < n) {
        x_out[i] = ((i & 1) == 0) ? -1.0 : 1.0;
        i = i + 1;
    }
}

void jb_blocked(int n, double *x_out)
{
    int i;
    int half;

    half = n / 2;
    i = 0;
    while (i < n) {
        x_out[i] = (i < half) ? -1.0 : 1.0;
        i = i + 1;
    }
}

void jb_random_balanced(int n, jb_rng *rng, double *x_out)
{
    int i;
    int j;
    double tmp;
    uint64_t r;

    jb_blocked(n, x_out);
    i = n - 1;
    while (i > 0) {
        r = jb_rng_next_u64(rng);
        j = (int)(r % (uint64_t)(i + 1));
        tmp = x_out[i];
        x_out[i] = x_out[j];
        x_out[j] = tmp;
        i = i - 1;
    }
}

double jb_log_sum_exp(int n, const double *vals)
{
    int i;
    double vmax;
    double acc;
    double res;

    vmax = vals[0];
    i = 1;
    while (i < n) {
        if (vals[i] > vmax) {
            vmax = vals[i];
        }
        i = i + 1;
    }

    acc = 0.0;
    i = 0;
    while (i < n) {
        acc = acc + exp(vals[i] - vmax);
        i = i + 1;
    }
    res = vmax + log(acc);
    return res;
}

double jb_dot(int n, const double *a, const double *b)
{
    int i;
    double acc;

    acc = 0.0;
    i = 0;
    while (i < n) {
        acc = acc + a[i] * b[i];
        i = i + 1;
    }
    return acc;
}
