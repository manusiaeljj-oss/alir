/* Runtime helper float Alir v3.6 (ADR 0012/0013).
 * Satu implementasi inti untuk backend C hasil generate dan interpreter
 * (lewat FFI). Nilai float adalah pola bit binary64 dalam int64_t. */
#ifndef ALIR_FLOAT_RT_H
#define ALIR_FLOAT_RT_H
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifndef ALIR_UNUSED
#define ALIR_UNUSED __attribute__((unused))
#endif
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

#define ALIR_F_OK 0
#define ALIR_F_OVERFLOW 1
#define ALIR_F_DIV0 2
#define ALIR_F_DOMAIN 3
#define ALIR_F_RANGE 4
#define ALIR_F_INVALID 5

#define ALIR_F_OP_ADD 1
#define ALIR_F_OP_SUB 2
#define ALIR_F_OP_MUL 3
#define ALIR_F_OP_DIV 4
#define ALIR_F_OP_NEG 5
#define ALIR_F_OP_TO_I 6
#define ALIR_F_OP_FROM_I 7
#define ALIR_F_OP_BIT 8
#define ALIR_F_OP_FROM_BIT 9
#define ALIR_F_OP_F32_BIT 10
#define ALIR_F_OP_F32_FROM_BIT 11
#define ALIR_F_OP_SQRT 12
#define ALIR_F_OP_ABS 13
#define ALIR_F_OP_FLOOR 14
#define ALIR_F_OP_CEIL 15
#define ALIR_F_OP_TRUNC 16
#define ALIR_F_OP_FMIN 17
#define ALIR_F_OP_FMAX 18
#define ALIR_F_OP_FMOD 19
#define ALIR_F_OP_SIN 20
#define ALIR_F_OP_COS 21
#define ALIR_F_OP_ATAN2 22
#define ALIR_F_OP_EXP 23
#define ALIR_F_OP_LOG 24
#define ALIR_F_OP_POW 25
#define ALIR_F_OP_EQ 30
#define ALIR_F_OP_NE 31
#define ALIR_F_OP_LT 32
#define ALIR_F_OP_LE 33
#define ALIR_F_OP_GT 34
#define ALIR_F_OP_GE 35
#define ALIR_F_OP_ADD_RAW 101
#define ALIR_F_OP_SUB_RAW 102
#define ALIR_F_OP_MUL_RAW 103
#define ALIR_F_OP_DIV_RAW 104
#define ALIR_F_OP_NEG_RAW 105
#define ALIR_F_OP_TO_I_RAW 106
#define ALIR_F_OP_FROM_BIT_RAW 109
#define ALIR_F_OP_F32_BIT_RAW 110
#define ALIR_F_OP_F32_FROM_BIT_RAW 111
#define ALIR_F_OP_SQRT_RAW 112
#define ALIR_F_OP_FMOD_RAW 119
#define ALIR_F_OP_EXP_RAW 123
#define ALIR_F_OP_LOG_RAW 124
#define ALIR_F_OP_POW_RAW 125

static ALIR_UNUSED uint64_t alir_f_d2b(double d) {
    uint64_t u;
    memcpy(&u, &d, sizeof(u));
    return u;
}
static ALIR_UNUSED double alir_f_b2d(uint64_t u) {
    double d;
    memcpy(&d, &u, sizeof(d));
    return d;
}
static ALIR_UNUSED int alir_f_bits_nan(uint64_t u) {
    return ((u >> 52) & UINT64_C(0x7ff)) == UINT64_C(0x7ff) &&
           (u & UINT64_C(0xfffffffffffff)) != 0;
}
static ALIR_UNUSED int alir_f_bits_inf(uint64_t u) {
    return ((u >> 52) & UINT64_C(0x7ff)) == UINT64_C(0x7ff) &&
           (u & UINT64_C(0xfffffffffffff)) == 0;
}
static ALIR_UNUSED int alir_f_bits_finite(uint64_t u) {
    return ((u >> 52) & UINT64_C(0x7ff)) != UINT64_C(0x7ff);
}
static ALIR_UNUSED int alir_f_bits_sign(uint64_t u) {
    return (int)(u >> 63);
}
static ALIR_UNUSED uint64_t alir_f_nan_bits(int sign) {
    return (sign ? UINT64_C(0xfff8000000000000) : UINT64_C(0x7ff8000000000000));
}
static ALIR_UNUSED uint64_t alir_f_inf_bits(int sign) {
    return (sign ? UINT64_C(0xfff0000000000000) : UINT64_C(0x7ff0000000000000));
}

static ALIR_UNUSED int64_t alir_f_add_c(int64_t a, int64_t b, int *st) {
    uint64_t r = alir_f_d2b(alir_f_b2d((uint64_t)a) + alir_f_b2d((uint64_t)b));
    if (!alir_f_bits_finite(r)) { *st = ALIR_F_OVERFLOW; }
    return (int64_t)r;
}
static ALIR_UNUSED int64_t alir_f_sub_c(int64_t a, int64_t b, int *st) {
    uint64_t r = alir_f_d2b(alir_f_b2d((uint64_t)a) - alir_f_b2d((uint64_t)b));
    if (!alir_f_bits_finite(r)) { *st = ALIR_F_OVERFLOW; }
    return (int64_t)r;
}
static ALIR_UNUSED int64_t alir_f_mul_c(int64_t a, int64_t b, int *st) {
    uint64_t r = alir_f_d2b(alir_f_b2d((uint64_t)a) * alir_f_b2d((uint64_t)b));
    if (!alir_f_bits_finite(r)) { *st = ALIR_F_OVERFLOW; }
    return (int64_t)r;
}
static ALIR_UNUSED int64_t alir_f_div_c(int64_t a, int64_t b, int *st) {
    double x = alir_f_b2d((uint64_t)a);
    double y = alir_f_b2d((uint64_t)b);
    uint64_t r;
    if (y == 0.0) { *st = ALIR_F_DIV0; return 0; }
    r = alir_f_d2b(x / y);
    if (!alir_f_bits_finite(r)) { *st = ALIR_F_OVERFLOW; }
    return (int64_t)r;
}
static ALIR_UNUSED int64_t alir_f_div_raw(int64_t a, int64_t b) {
    double x = alir_f_b2d((uint64_t)a);
    double y = alir_f_b2d((uint64_t)b);
    if (y == 0.0) {
        uint64_t su = (uint64_t)a, sv = (uint64_t)b;
        if (alir_f_bits_nan(su) || x == 0.0) {
            return (int64_t)alir_f_nan_bits(alir_f_bits_sign(su) ^ alir_f_bits_sign(sv));
        }
        return (int64_t)alir_f_inf_bits(alir_f_bits_sign(su) ^ alir_f_bits_sign(sv));
    }
    return (int64_t)alir_f_d2b(x / y);
}
static ALIR_UNUSED int64_t alir_f_neg(int64_t a) {
    return (int64_t)((uint64_t)a ^ UINT64_C(0x8000000000000000));
}
static ALIR_UNUSED int64_t alir_f_to_i_c(int64_t a, int *st) {
    double x = alir_f_b2d((uint64_t)a);
    if (!(x >= -9223372036854775808.0 && x < 9223372036854775808.0)) {
        *st = ALIR_F_RANGE;
        return 0;
    }
    return (int64_t)x;
}
static ALIR_UNUSED int64_t alir_f_to_i_raw(int64_t a) {
    uint64_t u = (uint64_t)a;
    double x = alir_f_b2d(u);
    if (alir_f_bits_nan(u)) { return 0; }
    if (x >= 9223372036854775808.0) { return INT64_MAX; }
    if (x < -9223372036854775808.0) { return INT64_MIN; }
    return (int64_t)x;
}
static ALIR_UNUSED int64_t alir_f_from_i(int64_t a) {
    return (int64_t)alir_f_d2b((double)a);
}
static ALIR_UNUSED int64_t alir_f_from_bit_c(int64_t a, int *st) {
    if (!alir_f_bits_finite((uint64_t)a)) { *st = ALIR_F_INVALID; return 0; }
    return a;
}
static ALIR_UNUSED double alir_f_f32_val(uint32_t u) {
    float f;
    memcpy(&f, &u, sizeof(f));
    return (double)f;
}
static ALIR_UNUSED int64_t alir_f_f32_bit_c(int64_t a, int *st) {
    uint64_t u = (uint64_t)a;
    double x = alir_f_b2d(u);
    double mx = alir_f_f32_val(UINT32_C(0x7f7fffff));
    float f;
    uint32_t r;
    if (!alir_f_bits_finite(u)) { *st = ALIR_F_INVALID; return 0; }
    if (x > mx || x < -mx) { *st = ALIR_F_OVERFLOW; return 0; }
    f = (float)x;
    memcpy(&r, &f, sizeof(r));
    return (int64_t)(uint64_t)r;
}
static ALIR_UNUSED int64_t alir_f_f32_bit_raw(int64_t a) {
    uint64_t u = (uint64_t)a;
    double x = alir_f_b2d(u);
    double mx = alir_f_f32_val(UINT32_C(0x7f7fffff));
    int sg = alir_f_bits_sign(u);
    float f;
    uint32_t r;
    if (alir_f_bits_nan(u)) {
        return (int64_t)(uint64_t)(sg ? UINT32_C(0xffc00000) : UINT32_C(0x7fc00000));
    }
    if (alir_f_bits_inf(u) || x > mx || x < -mx) {
        return (int64_t)(uint64_t)(sg ? UINT32_C(0xff800000) : UINT32_C(0x7f800000));
    }
    f = (float)x;
    memcpy(&r, &f, sizeof(r));
    return (int64_t)(uint64_t)r;
}
static ALIR_UNUSED int64_t alir_f_f32_from_bit_c(int64_t a, int *st) {
    uint32_t u = (uint32_t)(uint64_t)a;
    if (((u >> 23) & UINT32_C(0xff)) == UINT32_C(0xff)) {
        *st = ALIR_F_INVALID;
        return 0;
    }
    return (int64_t)alir_f_d2b(alir_f_f32_val(u));
}
static ALIR_UNUSED int64_t alir_f_f32_from_bit_raw(int64_t a) {
    uint32_t u = (uint32_t)(uint64_t)a;
    uint32_t ex = (u >> 23) & UINT32_C(0xff);
    uint32_t mant = u & UINT32_C(0x7fffff);
    int sg = (int)(u >> 31);
    if (ex == UINT32_C(0xff)) {
        if (mant == 0) { return (int64_t)alir_f_inf_bits(sg); }
        return (int64_t)alir_f_nan_bits(sg);
    }
    return (int64_t)alir_f_d2b(alir_f_f32_val(u));
}
static ALIR_UNUSED int64_t alir_f_eq_c(int64_t a, int64_t b) {
    return alir_f_b2d((uint64_t)a) == alir_f_b2d((uint64_t)b) ? 1 : 0;
}
static ALIR_UNUSED int64_t alir_f_ne_c(int64_t a, int64_t b) {
    return alir_f_b2d((uint64_t)a) != alir_f_b2d((uint64_t)b) ? 1 : 0;
}
static ALIR_UNUSED int64_t alir_f_lt_c(int64_t a, int64_t b) {
    return alir_f_b2d((uint64_t)a) < alir_f_b2d((uint64_t)b) ? 1 : 0;
}
static ALIR_UNUSED int64_t alir_f_le_c(int64_t a, int64_t b) {
    return alir_f_b2d((uint64_t)a) <= alir_f_b2d((uint64_t)b) ? 1 : 0;
}
static ALIR_UNUSED int64_t alir_f_gt_c(int64_t a, int64_t b) {
    return alir_f_b2d((uint64_t)a) > alir_f_b2d((uint64_t)b) ? 1 : 0;
}
static ALIR_UNUSED int64_t alir_f_ge_c(int64_t a, int64_t b) {
    return alir_f_b2d((uint64_t)a) >= alir_f_b2d((uint64_t)b) ? 1 : 0;
}

static ALIR_UNUSED int alir_f_scan_digits(const unsigned char *s, int64_t n,
                                          int64_t *ip, char *tmp, int64_t *kp) {
    int64_t i = *ip;
    int64_t cnt = 0;
    while (i < n && ((s[i] >= '0' && s[i] <= '9') || s[i] == '_')) {
        if (s[i] == '_') {
            if (cnt == 0 || i + 1 >= n || !(s[i + 1] >= '0' && s[i + 1] <= '9')) {
                return 0;
            }
            i = i + 1;
            continue;
        }
        if (*kp >= 4096) { return 0; }
        tmp[*kp] = (char)s[i];
        *kp = *kp + 1;
        cnt = cnt + 1;
        i = i + 1;
    }
    if (cnt == 0) { return 0; }
    *ip = i;
    return 1;
}

/* Validasi + parse desimal locale C. Status OVERFLOW tetap menulis bit Inf. */
static ALIR_UNUSED int alir_f_parse(const unsigned char *s, int64_t n, int64_t *out) {
    char tmp[4102];
    int64_t i = 0;
    int64_t k = 0;
    int seen_dot = 0;
    int seen_exp = 0;
    char *end = NULL;
    double v;
    if (s == NULL || n <= 0 || n > 4096) { return ALIR_F_INVALID; }
    if (s[0] == '+' || s[0] == '-') { tmp[k++] = (char)s[0]; i = 1; }
    if (i >= n) { return ALIR_F_INVALID; }
    if (s[i] == '.') {
        seen_dot = 1;
        tmp[k++] = '.';
        i = i + 1;
        if (!alir_f_scan_digits(s, n, &i, tmp, &k)) { return ALIR_F_INVALID; }
    } else if (s[i] >= '0' && s[i] <= '9') {
        if (!alir_f_scan_digits(s, n, &i, tmp, &k)) { return ALIR_F_INVALID; }
        if (i < n && s[i] == '.') {
            seen_dot = 1;
            tmp[k++] = '.';
            i = i + 1;
            if (!alir_f_scan_digits(s, n, &i, tmp, &k)) { return ALIR_F_INVALID; }
        }
    } else {
        return ALIR_F_INVALID;
    }
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        seen_exp = 1;
        tmp[k++] = 'e';
        i = i + 1;
        if (i < n && (s[i] == '+' || s[i] == '-')) { tmp[k++] = (char)s[i]; i = i + 1; }
        if (!alir_f_scan_digits(s, n, &i, tmp, &k)) { return ALIR_F_INVALID; }
    }
    if (i != n) { return ALIR_F_INVALID; }
    if (!seen_dot && !seen_exp) { return ALIR_F_INVALID; }
    if (k >= (int64_t)sizeof(tmp) - 1) { return ALIR_F_INVALID; }
    tmp[k] = '\0';
    errno = 0;
    v = strtod(tmp, &end);
    if (end != tmp + k) { return ALIR_F_INVALID; }
    *out = (int64_t)alir_f_d2b(v);
    if (!alir_f_bits_finite((uint64_t)*out)) { return ALIR_F_OVERFLOW; }
    return ALIR_F_OK;
}

__attribute__((used)) static int64_t ffi_fparse(const void *s, int64_t n, void *out) {
    int64_t bits = 0;
    int st = alir_f_parse((const unsigned char *)s, n, &bits);
    if (out != NULL) { memcpy(out, &bits, sizeof(bits)); }
    return (int64_t)st;
}


/* --- Matematika deterministik tanpa libm (ADR 0013) --- */
static ALIR_UNUSED double alir_f_sqrt_d(double x) {
#if defined(__aarch64__)
    double r;
    __asm__("fsqrt %d0, %d1" : "=w"(r) : "w"(x));
    return r;
#elif defined(__x86_64__)
    double r;
    __asm__("sqrtsd %1, %0" : "=x"(r) : "x"(x));
    return r;
#else
    double r;
    if (x == 0.0) { return x; }
    r = x > 1.0 ? x * 0.5 : (x + 1.0) * 0.5;
    for (int i = 0; i < 60; i++) { r = 0.5 * (r + x / r); }
    return r;
#endif
}
static ALIR_UNUSED double alir_f_abs_d(double x) {
    return alir_f_b2d(alir_f_d2b(x) & UINT64_C(0x7fffffffffffffff));
}
static ALIR_UNUSED double alir_f_trunc_d(double x) {
    uint64_t u = alir_f_d2b(x);
    int e = (int)((u >> 52) & UINT64_C(0x7ff)) - 1023;
    int64_t q;
    if (!alir_f_bits_finite(u) || e >= 52) { return x; }
    if (e < 0) {
        return alir_f_b2d(u & UINT64_C(0x8000000000000000));
    }
    q = (int64_t)x;
    if (q == 0) { return alir_f_b2d(u & UINT64_C(0x8000000000000000)); }
    return (double)q;
}
static ALIR_UNUSED double alir_f_floor_d(double x) {
    double t = alir_f_trunc_d(x);
    if (!alir_f_bits_finite(alir_f_d2b(x))) { return x; }
    if (t == x) { return x; }
    return x < t ? t - 1.0 : t;
}
static ALIR_UNUSED double alir_f_ceil_d(double x) {
    double t = alir_f_trunc_d(x);
    if (!alir_f_bits_finite(alir_f_d2b(x))) { return x; }
    if (t == x) { return x; }
    return x > t ? t + 1.0 : t;
}
static ALIR_UNUSED double alir_f_fmod_d(double x, double y) {
    double ax, ay, t;
    if (y == 0.0 || alir_f_bits_nan(alir_f_d2b(x)) || alir_f_bits_nan(alir_f_d2b(y))) {
        return alir_f_b2d(alir_f_nan_bits(0));
    }
    ax = alir_f_abs_d(x);
    ay = alir_f_abs_d(y);
    if (alir_f_bits_inf(alir_f_d2b(ax))) { return alir_f_b2d(alir_f_nan_bits(0)); }
    if (ax == 0.0 || alir_f_bits_inf(alir_f_d2b(ay))) { return x; }
    if (ax < ay) { return x; }
    while (ax >= ay) {
        double half = ax * 0.5;
        double lim = alir_f_b2d(UINT64_C(0x7fdfffffffffffff));
        t = ay;
        while (t <= half && t <= lim) { t = t * 2.0; }
        if (t > ax) { break; }
        ax = ax - t;
    }
    if (ax == 0.0) { return alir_f_b2d(alir_f_bits_sign(alir_f_d2b(x)) ? UINT64_C(0x8000000000000000) : UINT64_C(0)); }
    return alir_f_bits_sign(alir_f_d2b(x)) ? -ax : ax;
}
static ALIR_UNUSED double alir_f_scalbn_d(double x, int n) {
    if (x == 0.0 || !alir_f_bits_finite(alir_f_d2b(x))) { return x; }
    if (n > 1024) { return (x < 0.0) ? -1.0 / 0.0 : 1.0 / 0.0; }
    while (n > 0) { x = x * 2.0; n = n - 1; }
    while (n < 0) { x = x * 0.5; n = n + 1; }
    return x;
}
#define ALIR_F_PI 3.14159265358979323846
#define ALIR_F_PI_LO 1.22464679914735317717e-16
#define ALIR_F_PI2_HI 1.57079632679489655800
#define ALIR_F_PI2_MID 6.12323399573676603587e-17
#define ALIR_F_PI2_LO (-1.4973849048591698e-33)
#define ALIR_F_LN2_HI 0.69314718055994530942
#define ALIR_F_LN2_LO 2.3190468138462996e-17
#define ALIR_F_INV_PI2 0.63661977236758134308

static ALIR_UNUSED double alir_f_sin_poly(double r) {
    volatile double r2 = r * r;
    double term = r;
    double sum = r;
    int k;
    for (k = 1; k <= 9; k++) {
        term = -term * r2 / (double)((2 * k) * (2 * k + 1));
        sum = sum + term;
    }
    return sum;
}
static ALIR_UNUSED double alir_f_cos_poly(double r) {
    volatile double r2 = r * r;
    double term = 1.0;
    double sum = 1.0;
    int k;
    for (k = 1; k <= 10; k++) {
        term = -term * r2 / (double)((2 * k - 1) * (2 * k));
        sum = sum + term;
    }
    return sum;
}
static ALIR_UNUSED void alir_f_sincos_d(double x, double *sp, double *cp) {
    double s = 0.0, c = 1.0;
    double r, q;
    int64_t k;
    int quad;
    if (!alir_f_bits_finite(alir_f_d2b(x))) {
        *sp = alir_f_b2d(alir_f_nan_bits(0));
        *cp = alir_f_b2d(alir_f_nan_bits(0));
        return;
    }
    if (x > 1.0e15 || x < -1.0e15) {
        x = alir_f_fmod_d(x, 6.28318530717958647693);
    }
    q = x * ALIR_F_INV_PI2;
    if (q >= 0.0) { k = (int64_t)(q + 0.5); }
    else { k = (int64_t)(q - 0.5); }
    r = ((x - (double)k * ALIR_F_PI2_HI) - (double)k * ALIR_F_PI2_MID) -
        (double)k * ALIR_F_PI2_LO;
    quad = (int)(k % 4);
    if (quad < 0) { quad = quad + 4; }
    if (quad == 0) { s = alir_f_sin_poly(r); c = alir_f_cos_poly(r); }
    else if (quad == 1) { s = alir_f_cos_poly(r); c = -alir_f_sin_poly(r); }
    else if (quad == 2) { s = -alir_f_sin_poly(r); c = -alir_f_cos_poly(r); }
    else { s = -alir_f_cos_poly(r); c = alir_f_sin_poly(r); }
    *sp = s; *cp = c;
}
static ALIR_UNUSED double alir_f_sin_d(double x) {
    double s, c; alir_f_sincos_d(x, &s, &c); return s;
}
static ALIR_UNUSED double alir_f_cos_d(double x) {
    double s, c; alir_f_sincos_d(x, &s, &c); return c;
}
static ALIR_UNUSED double alir_f_exp_d(double x) {
    double kd, r, term, sum;
    int64_t k;
    if (alir_f_bits_nan(alir_f_d2b(x))) { return x; }
    if (alir_f_bits_inf(alir_f_d2b(x))) { return x > 0.0 ? x : 0.0; }
    if (x > 709.782712893384) { return alir_f_b2d(alir_f_inf_bits(0)); }
    if (x < -745.1332191019412) { return 0.0; }
    if (x > 0.0) { k = (int64_t)(x / ALIR_F_LN2_HI + 0.5); }
    else { k = (int64_t)(x / ALIR_F_LN2_HI - 0.5); }
    kd = (double)k;
    r = (x - kd * ALIR_F_LN2_HI) - kd * ALIR_F_LN2_LO;
    term = 1.0; sum = 1.0;
    for (int i = 1; i <= 18; i++) {
        term = term * r / (double)i;
        sum = sum + term;
    }
    return alir_f_scalbn_d(sum, (int)k);
}
static ALIR_UNUSED double alir_f_log_d(double x) {
    uint64_t u;
    int e;
    double m, z, z2, term, sum;
    if (alir_f_bits_nan(alir_f_d2b(x))) { return x; }
    if (x == 0.0) { return alir_f_b2d(alir_f_inf_bits(1)); }
    if (x < 0.0) { return alir_f_b2d(alir_f_nan_bits(0)); }
    if (alir_f_bits_inf(alir_f_d2b(x))) { return x; }
    u = alir_f_d2b(x);
    e = (int)((u >> 52) & UINT64_C(0x7ff));
    if (e == 0) {
        x = x * 4503599627370496.0;
        u = alir_f_d2b(x);
        e = (int)((u >> 52) & UINT64_C(0x7ff));
        e = e - 52;
    }
    e = e - 1023;
    m = alir_f_b2d((u & UINT64_C(0xfffffffffffff)) | UINT64_C(0x3ff0000000000000));
    if (m > 1.4142135623730951) { m = m * 0.5; e = e + 1; }
    z = (m - 1.0) / (m + 1.0);
    z2 = z * z;
    term = z; sum = z;
    for (int i = 1; i <= 15; i++) {
        term = term * z2;
        sum = sum + term / (double)(2 * i + 1);
    }
    return ((double)e * ALIR_F_LN2_HI + 2.0 * sum) + (double)e * ALIR_F_LN2_LO;
}
static ALIR_UNUSED double alir_f_atan_d(double x) {
    double ax = alir_f_abs_d(x);
    double y, z, term, sum;
    int neg = x < 0.0;
    if (alir_f_bits_nan(alir_f_d2b(x))) { return x; }
    if (ax > 1.0) {
        double r = ALIR_F_PI2_HI - alir_f_atan_d(1.0 / ax) -
                   (ax > 1.0e300 ? 0.0 : 0.0);
        return neg ? -r : r;
    }
    if (ax > 0.41421356237309503) {
        y = (ax - 1.0) / (ax + 1.0);
        z = y * y;
        term = y; sum = y;
        for (int i = 1; i <= 18; i++) { term = -term * z; sum = sum + term / (double)(2 * i + 1); }
        {
            double r = 0.7853981633974483 + sum;
            return neg ? -r : r;
        }
    }
    z = ax * ax;
    term = ax; sum = ax;
    for (int i = 1; i <= 18; i++) { term = -term * z; sum = sum + term / (double)(2 * i + 1); }
    return neg ? -sum : sum;
}
static ALIR_UNUSED double alir_f_atan2_d(double y, double x) {
    if (alir_f_bits_nan(alir_f_d2b(y)) || alir_f_bits_nan(alir_f_d2b(x))) {
        return alir_f_b2d(alir_f_nan_bits(0));
    }
    if (x == 0.0) {
        if (y > 0.0) { return ALIR_F_PI2_HI; }
        if (y < 0.0) { return -ALIR_F_PI2_HI; }
        if (alir_f_bits_sign(alir_f_d2b(x))) {
            return alir_f_bits_sign(alir_f_d2b(y)) ? -ALIR_F_PI : ALIR_F_PI;
        }
        return alir_f_bits_sign(alir_f_d2b(y)) ? -0.0 : 0.0;
    }
    if (x > 0.0) { return alir_f_atan_d(y / x); }
    if (y >= 0.0) { return ALIR_F_PI - alir_f_atan_d(-y / x); }
    return -ALIR_F_PI - alir_f_atan_d(-y / x);
}
static ALIR_UNUSED double alir_f_pow_d(double a, double b, int *st) {
    int neg = 0, isint = 0, odd = 0, bneg = 0;
    int64_t ib = 0;
    double ab = alir_f_abs_d(b);
    double r;
    if (b == 0.0) { return 1.0; }
    if (a == 1.0) { return 1.0; }
    if (a == 0.0) {
        if (b > 0.0) { return 0.0; }
        *st = ALIR_F_OVERFLOW;
        return alir_f_b2d(alir_f_inf_bits(alir_f_bits_sign(alir_f_d2b(a)) && 0));
    }
    if (ab < 9007199254740992.0 && alir_f_trunc_d(b) == b) {
        isint = 1;
        ib = (int64_t)b;
    }
    if (a < 0.0) {
        if (!isint) {
            *st = ALIR_F_DOMAIN;
            return alir_f_b2d(alir_f_nan_bits(0));
        }
        neg = 1;
        odd = (ib % 2) != 0;
        a = -a;
    }
    if (isint && ib <= 64 && ib >= -64) {
        int64_t n = ib < 0 ? -ib : ib;
        double base = a, acc = 1.0;
        bneg = ib < 0;
        while (n > 0) {
            if (n & 1) { acc = acc * base; }
            n = n >> 1;
            if (n > 0) { base = base * base; }
        }
        if (!alir_f_bits_finite(alir_f_d2b(acc))) {
            *st = ALIR_F_OVERFLOW;
        }
        if (bneg) {
            if (acc == 0.0) { *st = ALIR_F_OVERFLOW; return alir_f_b2d(alir_f_inf_bits(0)); }
            acc = 1.0 / acc;
            if (!alir_f_bits_finite(alir_f_d2b(acc))) { *st = ALIR_F_OVERFLOW; }
        }
        if (neg && odd) { acc = -acc; }
        return acc;
    }
    r = b * alir_f_log_d(a);
    if (alir_f_bits_nan(alir_f_d2b(r))) {
        *st = ALIR_F_DOMAIN;
        return r;
    }
    if (r > 709.782712893384) {
        *st = ALIR_F_OVERFLOW;
        return alir_f_b2d(alir_f_inf_bits(0));
    }
    if (r < -745.1332191019412) { return 0.0; }
    r = alir_f_exp_d(r);
    if (!alir_f_bits_finite(alir_f_d2b(r))) { *st = ALIR_F_OVERFLOW; }
    if (neg && odd) { r = -r; }
    return r;
}
static ALIR_UNUSED int64_t alir_f_sqrt_c(int64_t a, int *st, int raw) {
    uint64_t u = (uint64_t)a;
    double x = alir_f_b2d(u);
    if (alir_f_bits_nan(u)) { if (!raw) { *st = ALIR_F_DOMAIN; } return (int64_t)alir_f_nan_bits(0); }
    if (x < 0.0) {
        if (!raw) { *st = ALIR_F_DOMAIN; }
        return (int64_t)alir_f_nan_bits(0);
    }
    return (int64_t)alir_f_d2b(alir_f_sqrt_d(x));
}
static ALIR_UNUSED int64_t alir_f_exp_c(int64_t a, int *st, int raw) {
    double r = alir_f_exp_d(alir_f_b2d((uint64_t)a));
    if (!raw && !alir_f_bits_finite(alir_f_d2b(r))) { *st = ALIR_F_OVERFLOW; }
    return (int64_t)alir_f_d2b(r);
}
static ALIR_UNUSED int64_t alir_f_log_c(int64_t a, int *st, int raw) {
    double x = alir_f_b2d((uint64_t)a);
    double r;
    if (x <= 0.0 && !raw) { *st = ALIR_F_DOMAIN; return 0; }
    r = alir_f_log_d(x);
    if (!raw && !alir_f_bits_finite(alir_f_d2b(r))) { *st = ALIR_F_OVERFLOW; }
    return (int64_t)alir_f_d2b(r);
}
static ALIR_UNUSED int64_t alir_f_pow_c(int64_t a, int64_t b, int *st, int raw) {
    int lst = 0;
    double r = alir_f_pow_d(alir_f_b2d((uint64_t)a), alir_f_b2d((uint64_t)b), &lst);
    if (!raw && lst != 0) { *st = lst; }
    return (int64_t)alir_f_d2b(r);
}
static ALIR_UNUSED int64_t alir_f_fmod_c(int64_t a, int64_t b, int *st, int raw) {
    double x = alir_f_b2d((uint64_t)a), y = alir_f_b2d((uint64_t)b);
    if (y == 0.0 && !raw) { *st = ALIR_F_DIV0; return 0; }
    return (int64_t)alir_f_d2b(alir_f_fmod_d(x, y));
}

/* --- format dan parse (ADR 0013) --- */
static ALIR_UNUSED int alir_f_fmt_short(int64_t a, char *buf, int64_t cap) {
    uint64_t u = (uint64_t)a;
    double orig = alir_f_b2d(u);
    double r = 0.0;
    const char *fixed = NULL;
    int n = 0, p;
    char *end = NULL;
    if (cap < 8) { return -1; }
    if (alir_f_bits_nan(u)) { fixed = "NaN"; }
    else if (alir_f_bits_inf(u)) { fixed = alir_f_bits_sign(u) ? "-Inf" : "Inf"; }
    else if (u == 0) { fixed = "0.0"; }
    else if (u == UINT64_C(0x8000000000000000)) { fixed = "-0.0"; }
    if (fixed != NULL) {
        n = (int)strlen(fixed);
        if (n + 1 > cap) { return -1; }
        memcpy(buf, fixed, (size_t)n + 1);
        return n;
    }
    orig = alir_f_b2d(u);
    for (p = 1; p <= 17; p++) {
        n = snprintf(buf, (size_t)cap, "%.*g", p, orig);
        if (n <= 0 || n + 3 >= cap) { return -1; }
        errno = 0;
        r = strtod(buf, &end);
        if (end != NULL && *end == '\0' && (uint64_t)alir_f_d2b(r) == u) { break; }
    }
    if (p > 17) { return -1; }
    if (strchr(buf, '.') == NULL && strchr(buf, 'e') == NULL && strchr(buf, 'E') == NULL) {
        buf[n] = '.'; buf[n + 1] = '0'; buf[n + 2] = '\0'; n += 2;
    }
    return n;
}
static ALIR_UNUSED int alir_f_fmt_fixed(int64_t a, int64_t digit, char *buf, int64_t cap) {
    uint64_t u = (uint64_t)a;
    double v = alir_f_b2d(u);
    const char *fixed = NULL;
    int n;
    if (digit < 0 || digit > 17) { return -1; }
    if (cap < 8) { return -1; }
    if (alir_f_bits_nan(u)) { fixed = "NaN"; }
    else if (alir_f_bits_inf(u)) { fixed = alir_f_bits_sign(u) ? "-Inf" : "Inf"; }
    if (fixed != NULL) {
        n = (int)strlen(fixed);
        if (n + 1 > cap) { return -1; }
        memcpy(buf, fixed, (size_t)n + 1);
        return n;
    }
    if (cap > 600) { cap = 600; }
    n = snprintf(buf, (size_t)cap, "%.*f", (int)digit, v);
    if (n < 0 || (int64_t)n >= cap) { return -1; }
    return n;
}
__attribute__((used)) static int64_t ffi_ffmt(int64_t a, int64_t digit, int64_t fixed, void *buf, int64_t cap) {
    int n;
    if (fixed != 0) { n = alir_f_fmt_fixed(a, digit, (char *)buf, cap); }
    else { n = alir_f_fmt_short(a, (char *)buf, cap); }
    return (int64_t)n;
}


static ALIR_UNUSED int64_t alir_f_pred(int64_t op, int64_t a) {
    if (op == 220) return ((a >= 65 && a <= 90) || (a >= 97 && a <= 122) || a == 95) ? 1 : 0;
    if (op == 221) return (a >= 48 && a <= 57) ? 1 : 0;
    if (op == 222) return ((a >= 48 && a <= 57) || (a >= 65 && a <= 70) || (a >= 97 && a <= 102)) ? 1 : 0;
    if (op == 223) return (((a >= 65 && a <= 90) || (a >= 97 && a <= 122) || a == 95 || (a >= 48 && a <= 57))) ? 1 : 0;
    if (op == 224) {
        if (a == 40) return 30;
        if (a == 41) return 31;
        if (a == 123) return 32;
        if (a == 125) return 33;
        if (a == 91) return 34;
        if (a == 93) return 35;
        if (a == 44) return 36;
        if (a == 59) return 37;
        if (a == 58) return 38;
        if (a == 46) return 40;
        if (a == 43) return 50;
        if (a == 45) return 51;
        if (a == 42) return 52;
        if (a == 47) return 53;
        if (a == 37) return 54;
        if (a == 61) return 66;
        if (a == 60) return 60;
        if (a == 62) return 62;
        if (a == 33) return 59;
        if (a == 38) return 73;
        if (a == 124) return 74;
        if (a == 94) return 75;
        if (a == 126) return 76;
        return -1;
    }
    if (op == 225) {
        if (a >= 48 && a <= 57) return (int)(a - 48);
        if (a >= 65 && a <= 70) return (int)(a - 55);
        if (a >= 97 && a <= 102) return (int)(a - 87);
        return 99;
    }
    if (op == 226) return (a == 73 || a == 74 || a == 75) ? 1 : 0;
    if (op == 227) return (a == 77 || a == 78 || a == 79) ? 1 : 0;
    if (op == 228) return (a == 40 || a == 41 || a == 87 || a == 10 || a == 11 || a == 12 || a == 13 || a == 14 || a == 15) ? 1 : 0;
    if (op == 229) return (a == 60 || a == 61 || a == 63 || a == 64 || a == 65) ? 1 : 0;
    if (op == 230) {
        int64_t ops[51] = {1,2,3,4,5,6,10,11,12,13,14,15,20,21,22,23,25,26,27,28,29,30,31,32,33,34,35,36,37,40,41,87,83,80,81,82,84,85,86,90,91,92,93,94,42,44,46,48,50,51,70};
        int i;
        for (i = 0; i < 51; i++) { if (ops[i] == a) return 1; }
        return 0;
    }
    return 0;
}

static ALIR_UNUSED int64_t alir_f_i64op(int64_t op, int64_t a, int64_t b, int *st) {
    uint64_t ua = (uint64_t)a, ub = (uint64_t)b;
    if (op == 232) {
        const char *p = (const char *)(intptr_t)a;
        return (int64_t)(unsigned char)p[b];
    }
    if (op == 231) {
        switch ((int)a) {
            case 0: return (int64_t)(intptr_t)"akhir berkas";
            case 1: return (int64_t)(intptr_t)"identifier";
            case 2: return (int64_t)(intptr_t)"literal integer";
            case 3: return (int64_t)(intptr_t)"literal teks";
            case 4: return (int64_t)(intptr_t)"literal float";
            case 10: return (int64_t)(intptr_t)"'state'";
            case 11: return (int64_t)(intptr_t)"'fungsi'";
            case 12: return (int64_t)(intptr_t)"'kembali'";
            case 13: return (int64_t)(intptr_t)"'jika'";
            case 14: return (int64_t)(intptr_t)"'selain'";
            case 15: return (int64_t)(intptr_t)"'selama'";
            case 16: return (int64_t)(intptr_t)"'struktur'";
            case 17: return (int64_t)(intptr_t)"'enum'";
            case 18: return (int64_t)(intptr_t)"'benar'";
            case 19: return (int64_t)(intptr_t)"'salah'";
            case 20: return (int64_t)(intptr_t)"'impor'";
            case 21: return (int64_t)(intptr_t)"'unchecked'";
            case 22: return (int64_t)(intptr_t)"'publik'";
            case 23: return (int64_t)(intptr_t)"'sebagai'";
            case 24: return (int64_t)(intptr_t)"'kosong'";
            case 25: return (int64_t)(intptr_t)"'henti'";
            case 26: return (int64_t)(intptr_t)"'lanjut'";
            case 30: return (int64_t)(intptr_t)"'('";
            case 31: return (int64_t)(intptr_t)"')'";
            case 32: return (int64_t)(intptr_t)"'{'";
            case 33: return (int64_t)(intptr_t)"'}'";
            case 34: return (int64_t)(intptr_t)"'['";
            case 35: return (int64_t)(intptr_t)"']'";
            case 36: return (int64_t)(intptr_t)"','";
            case 37: return (int64_t)(intptr_t)"';'";
            case 38: return (int64_t)(intptr_t)"':'";
            case 39: return (int64_t)(intptr_t)"'->'";
            case 40: return (int64_t)(intptr_t)"'.'";
            case 50: return (int64_t)(intptr_t)"'+'";
            case 51: return (int64_t)(intptr_t)"'-'";
            case 52: return (int64_t)(intptr_t)"'*'";
            case 53: return (int64_t)(intptr_t)"'/'";
            case 54: return (int64_t)(intptr_t)"'%'";
            case 55: return (int64_t)(intptr_t)"'+%'";
            case 56: return (int64_t)(intptr_t)"'-%'";
            case 57: return (int64_t)(intptr_t)"'*%'";
            case 58: return (int64_t)(intptr_t)"'=='";
            case 72: return (int64_t)(intptr_t)"'!='";
            case 59: return (int64_t)(intptr_t)"'!'";
            case 60: return (int64_t)(intptr_t)"'<'";
            case 61: return (int64_t)(intptr_t)"'<='";
            case 62: return (int64_t)(intptr_t)"'>'";
            case 63: return (int64_t)(intptr_t)"'>='";
            case 64: return (int64_t)(intptr_t)"'&&'";
            case 65: return (int64_t)(intptr_t)"'||'";
            case 66: return (int64_t)(intptr_t)"'='";
            case 67: return (int64_t)(intptr_t)"'+='";
            case 68: return (int64_t)(intptr_t)"'-='";
            case 69: return (int64_t)(intptr_t)"'*='";
            case 70: return (int64_t)(intptr_t)"'/='";
            case 71: return (int64_t)(intptr_t)"'%='";
            case 73: return (int64_t)(intptr_t)"'&'";
            case 74: return (int64_t)(intptr_t)"'|'";
            case 75: return (int64_t)(intptr_t)"'^'";
            case 76: return (int64_t)(intptr_t)"'~'";
            case 77: return (int64_t)(intptr_t)"'<<'";
            case 78: return (int64_t)(intptr_t)"'>>'";
            case 79: return (int64_t)(intptr_t)"'>>>'";
            default: return (int64_t)(intptr_t)"token";
        }
    }
    uint64_t sh;
    if (op == 200) {
        int64_t z;
        return __builtin_add_overflow(a, b, &z) ? 1 : 0;
    }
    if (op == 201) {
        int64_t z;
        return __builtin_sub_overflow(a, b, &z) ? 1 : 0;
    }
    if (op == 202) {
        int64_t z;
        return __builtin_mul_overflow(a, b, &z) ? 1 : 0;
    }
    if (op == 203) return (int64_t)(ua + ub);
    if (op == 204) return (int64_t)(ua - ub);
    if (op == 205) return (int64_t)(UINT64_C(0) - ua);
    if (op == 206) return (int64_t)(ua * ub);
    if (op == 207) return (int64_t)(ua & ub);
    if (op == 208) return (int64_t)(ua | ub);
    if (op == 209) return (int64_t)(ua ^ ub);
    if (op == 210) return (int64_t)(~ua);
    if (op == 211) { sh = ub & 63u; return (int64_t)(ua << sh); }
    if (op == 212) {
        sh = ub & 63u;
        if (a >= 0) return (int64_t)(ua >> sh);
        return (int64_t)(~((~ua) >> sh));
    }
    if (op == 213) { sh = ub & 63u; return (int64_t)(ua >> sh); }
    if (op == 214) {
        int64_t r = a % 64;
        if (r < 0) r = r + 64;
        return r;
    }
    *st = ALIR_F_INVALID;
    return 0;
}

__attribute__((used)) static int64_t env_read(void *name, void *out, int64_t cap) {
    const char *v;
    int64_t len;
    if (name == (void *)0) { return -1; }
    v = getenv((const char *)name);
    if (v == NULL) { return -1; }
    len = (int64_t)strlen(v);
    if (cap < 0 || len > cap) { return -1; }
    if (len > 0 && out != (void *)0) { memcpy(out, v, (size_t)len); }
    return len;
}

__attribute__((used)) static int64_t envptr_null(void *p) {
    return p == (void *)0 ? 1 : 0;
}

__attribute__((used)) static int64_t ffi_fcall(int64_t op, int64_t a, int64_t b, void *out) {
    int st = ALIR_F_OK;
    int64_t r = 0;
    switch ((int)op) {
        case ALIR_F_OP_ADD: r = alir_f_add_c(a, b, &st); break;
        case ALIR_F_OP_SUB: r = alir_f_sub_c(a, b, &st); break;
        case ALIR_F_OP_MUL: r = alir_f_mul_c(a, b, &st); break;
        case ALIR_F_OP_DIV: r = alir_f_div_c(a, b, &st); break;
        case ALIR_F_OP_ADD_RAW: r = alir_f_add_c(a, b, &st); st = ALIR_F_OK; break;
        case ALIR_F_OP_SUB_RAW: r = alir_f_sub_c(a, b, &st); st = ALIR_F_OK; break;
        case ALIR_F_OP_MUL_RAW: r = alir_f_mul_c(a, b, &st); st = ALIR_F_OK; break;
        case ALIR_F_OP_DIV_RAW: r = alir_f_div_raw(a, b); break;
        case ALIR_F_OP_NEG: case ALIR_F_OP_NEG_RAW: r = alir_f_neg(a); break;
        case ALIR_F_OP_TO_I: r = alir_f_to_i_c(a, &st); break;
        case ALIR_F_OP_TO_I_RAW: r = alir_f_to_i_raw(a); break;
        case ALIR_F_OP_FROM_I: r = alir_f_from_i(a); break;
        case ALIR_F_OP_BIT: r = a; break;
        case ALIR_F_OP_FROM_BIT: r = alir_f_from_bit_c(a, &st); break;
        case ALIR_F_OP_FROM_BIT_RAW: r = a; break;
        case ALIR_F_OP_F32_BIT: r = alir_f_f32_bit_c(a, &st); break;
        case ALIR_F_OP_F32_BIT_RAW: r = alir_f_f32_bit_raw(a); break;
        case ALIR_F_OP_F32_FROM_BIT: r = alir_f_f32_from_bit_c(a, &st); break;
        case ALIR_F_OP_F32_FROM_BIT_RAW: r = alir_f_f32_from_bit_raw(a); break;
        case ALIR_F_OP_EQ: r = alir_f_eq_c(a, b); break;
        case ALIR_F_OP_NE: r = alir_f_ne_c(a, b); break;
        case ALIR_F_OP_LT: r = alir_f_lt_c(a, b); break;
        case ALIR_F_OP_LE: r = alir_f_le_c(a, b); break;
        case ALIR_F_OP_GT: r = alir_f_gt_c(a, b); break;
        case ALIR_F_OP_GE: r = alir_f_ge_c(a, b); break;
        case ALIR_F_OP_SQRT: r = alir_f_sqrt_c(a, &st, 0); break;
        case ALIR_F_OP_SQRT_RAW: r = alir_f_sqrt_c(a, &st, 1); break;
        case ALIR_F_OP_ABS: r = (int64_t)alir_f_d2b(alir_f_abs_d(alir_f_b2d((uint64_t)a))); break;
        case ALIR_F_OP_FLOOR: r = (int64_t)alir_f_d2b(alir_f_floor_d(alir_f_b2d((uint64_t)a))); break;
        case ALIR_F_OP_CEIL: r = (int64_t)alir_f_d2b(alir_f_ceil_d(alir_f_b2d((uint64_t)a))); break;
        case ALIR_F_OP_TRUNC: r = (int64_t)alir_f_d2b(alir_f_trunc_d(alir_f_b2d((uint64_t)a))); break;
        case ALIR_F_OP_FMIN: r = alir_f_lt_c(a, b) ? a : b; break;
        case ALIR_F_OP_FMAX: r = alir_f_gt_c(a, b) ? a : b; break;
        case ALIR_F_OP_FMOD: r = alir_f_fmod_c(a, b, &st, 0); break;
        case ALIR_F_OP_FMOD_RAW: r = alir_f_fmod_c(a, b, &st, 1); break;
        case ALIR_F_OP_SIN: r = (int64_t)alir_f_d2b(alir_f_sin_d(alir_f_b2d((uint64_t)a))); break;
        case ALIR_F_OP_COS: r = (int64_t)alir_f_d2b(alir_f_cos_d(alir_f_b2d((uint64_t)a))); break;
        case ALIR_F_OP_ATAN2: r = (int64_t)alir_f_d2b(alir_f_atan2_d(alir_f_b2d((uint64_t)a), alir_f_b2d((uint64_t)b))); break;
        case ALIR_F_OP_EXP: r = alir_f_exp_c(a, &st, 0); break;
        case ALIR_F_OP_EXP_RAW: r = alir_f_exp_c(a, &st, 1); break;
        case ALIR_F_OP_LOG: r = alir_f_log_c(a, &st, 0); break;
        case ALIR_F_OP_LOG_RAW: r = alir_f_log_c(a, &st, 1); break;
        case ALIR_F_OP_POW: r = alir_f_pow_c(a, b, &st, 0); break;
        case ALIR_F_OP_POW_RAW: r = alir_f_pow_c(a, b, &st, 1); break;
        case 200: case 201: case 202: case 203: case 204: case 205: case 206:
        case 207: case 208: case 209: case 210: case 211: case 212: case 213:
        case 214:
            r = alir_f_i64op(op, a, b, &st); break;
        case 220: case 221: case 222: case 223: case 224: case 225:
        case 226: case 227: case 228: case 229: case 230:
            r = alir_f_pred(op, a); break;
        case 242: {
            const char *p = (const char *)(intptr_t)a;
            r = (p == NULL) ? 0 : (int64_t)(intptr_t)getenv(p);
            break;
        }
        case 243: {
            const char *p = (const char *)(intptr_t)a;
            r = (p == NULL) ? -1 : (int64_t)access(p, (int)b);
            break;
        }
        default: st = ALIR_F_INVALID; break;
    }
    if (out != NULL) { memcpy(out, &r, sizeof(r)); }
    return (int64_t)st;
}

#endif
