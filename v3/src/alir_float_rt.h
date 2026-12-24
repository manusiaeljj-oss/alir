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

static ALIR_UNUSED int64_t ffi_fparse(const void *s, int64_t n, void *out) {
    int64_t bits = 0;
    int st = alir_f_parse((const unsigned char *)s, n, &bits);
    if (out != NULL) { memcpy(out, &bits, sizeof(bits)); }
    return (int64_t)st;
}

static ALIR_UNUSED int64_t ffi_fcall(int64_t op, int64_t a, int64_t b, void *out) {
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
        default: st = ALIR_F_INVALID; break;
    }
    if (out != NULL) { memcpy(out, &r, sizeof(r)); }
    return (int64_t)st;
}
#endif
