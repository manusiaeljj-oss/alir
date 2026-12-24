
static ALIR_UNUSED void alir_f_panic_st(int st, int64_t l, int64_t c) {
    if (st == ALIR_F_OK) { return; }
    if (st == ALIR_F_OVERFLOW) { alir_panic(1, l, c); }
    else if (st == ALIR_F_DIV0) { alir_panic(2, l, c); }
    else if (st == ALIR_F_RANGE) { alir_panic(5, l, c); }
    else { alir_panic(6, l, c); }
}
static ALIR_UNUSED int64_t alir_f_add_chk(int64_t a, int64_t b, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r = alir_f_add_c(a, b, &st); alir_f_panic_st(st, l, c); return r;
}
static ALIR_UNUSED int64_t alir_f_sub_chk(int64_t a, int64_t b, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r = alir_f_sub_c(a, b, &st); alir_f_panic_st(st, l, c); return r;
}
static ALIR_UNUSED int64_t alir_f_mul_chk(int64_t a, int64_t b, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r = alir_f_mul_c(a, b, &st); alir_f_panic_st(st, l, c); return r;
}
static ALIR_UNUSED int64_t alir_f_div_chk(int64_t a, int64_t b, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r = alir_f_div_c(a, b, &st); alir_f_panic_st(st, l, c); return r;
}
static ALIR_UNUSED int64_t alir_f_add_raw(int64_t a, int64_t b) {
    int st = ALIR_F_OK; return alir_f_add_c(a, b, &st);
}
static ALIR_UNUSED int64_t alir_f_sub_raw(int64_t a, int64_t b) {
    int st = ALIR_F_OK; return alir_f_sub_c(a, b, &st);
}
static ALIR_UNUSED int64_t alir_f_mul_raw(int64_t a, int64_t b) {
    int st = ALIR_F_OK; return alir_f_mul_c(a, b, &st);
}
static ALIR_UNUSED int64_t alir_bi_ke_float(int64_t i) { return alir_f_from_i(i); }
static ALIR_UNUSED int64_t alir_bi_ke_int(int64_t a, int64_t raw, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r;
    if (raw != 0) { return alir_f_to_i_raw(a); }
    r = alir_f_to_i_c(a, &st);
    alir_f_panic_st(st, l, c);
    return r;
}
static ALIR_UNUSED int64_t alir_bi_float_bit(int64_t a) { return a; }
static ALIR_UNUSED int64_t alir_bi_float_dari_bit(int64_t a, int64_t raw, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r;
    if (raw != 0) { return a; }
    r = alir_f_from_bit_c(a, &st);
    alir_f_panic_st(st, l, c);
    return r;
}
static ALIR_UNUSED int64_t alir_bi_f32_bit(int64_t a, int64_t raw, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r;
    if (raw != 0) { return alir_f_f32_bit_raw(a); }
    r = alir_f_f32_bit_c(a, &st);
    alir_f_panic_st(st, l, c);
    return r;
}
static ALIR_UNUSED int64_t alir_bi_f32_dari_bit(int64_t a, int64_t raw, int64_t l, int64_t c) {
    int st = ALIR_F_OK; int64_t r;
    if (raw != 0) { return alir_f_f32_from_bit_raw(a); }
    r = alir_f_f32_from_bit_c(a, &st);
    alir_f_panic_st(st, l, c);
    return r;
}
static ALIR_UNUSED int64_t alir_bi_fmath(int64_t op, int64_t a, int64_t b, int64_t raw, int64_t l, int64_t c) {
    int64_t r = 0;
    int64_t st = 0;
    if (raw != 0 && (op == ALIR_F_OP_SQRT || op == ALIR_F_OP_FMOD ||
                     op == ALIR_F_OP_EXP || op == ALIR_F_OP_LOG || op == ALIR_F_OP_POW)) {
        op = op + 100;
    }
    st = ffi_fcall(op, a, b, &r);
    alir_f_panic_st((int)st, l, c);
    return r;
}
static ALIR_UNUSED int64_t alir_bi_float_valid(int64_t h) {
    int64_t n = alir_slen(h);
    int64_t bits = 0;
    const unsigned char *p;
    if (n <= 0 || n > 4096) { return 0; }
    p = alir_sbytes + alir_sinfo[h * 2];
    return alir_f_parse(p, n, &bits) == ALIR_F_OK ? 1 : 0;
}
static ALIR_UNUSED int64_t alir_bi_float_dari_teks(int64_t h, int64_t raw, int64_t l, int64_t c) {
    int64_t n = alir_slen(h);
    int64_t bits = 0;
    int st;
    const unsigned char *p;
    if (n <= 0 || n > 4096) { alir_panic(6, l, c); }
    p = alir_sbytes + alir_sinfo[h * 2];
    st = alir_f_parse(p, n, &bits);
    if (st == ALIR_F_OVERFLOW && raw != 0) { return bits; }
    if (st != ALIR_F_OK) { alir_panic(6, l, c); }
    return bits;
}
static ALIR_UNUSED int64_t alir_bi_float_cetak(int64_t a, int64_t l, int64_t c) {
    char buf[512];
    int n = alir_f_fmt_short(a, buf, (int64_t)sizeof(buf));
    if (n < 0) { alir_panic(6, l, c); }
    return alir_snew((const unsigned char *)buf, (int64_t)n, l, c);
}
static ALIR_UNUSED int64_t alir_bi_float_cetak_tetap(int64_t a, int64_t digit, int64_t l, int64_t c) {
    char buf[600];
    int n;
    if (digit < 0 || digit > 17) { alir_panic(6, l, c); }
    n = alir_f_fmt_fixed(a, digit, buf, (int64_t)sizeof(buf));
    if (n < 0) { alir_panic(6, l, c); }
    return alir_snew((const unsigned char *)buf, (int64_t)n, l, c);
}
static ALIR_UNUSED int64_t alir_bi_float_op(int64_t bid, int64_t a, int64_t b, int64_t raw, int64_t l, int64_t c) {
    switch ((int)bid) {
        case 39: return alir_bi_ke_float(a);
        case 40: return alir_bi_ke_int(a, raw, l, c);
        case 41: return a;
        case 42: return alir_bi_float_dari_bit(a, raw, l, c);
        case 43: return alir_bi_f32_bit(a, raw, l, c);
        case 44: return alir_bi_f32_dari_bit(a, raw, l, c);
        case 45: return alir_bi_fmath(ALIR_F_OP_SQRT, a, b, raw, l, c);
        case 46: return alir_bi_fmath(ALIR_F_OP_ABS, a, b, raw, l, c);
        case 47: return alir_bi_fmath(ALIR_F_OP_FLOOR, a, b, raw, l, c);
        case 48: return alir_bi_fmath(ALIR_F_OP_CEIL, a, b, raw, l, c);
        case 49: return alir_bi_fmath(ALIR_F_OP_TRUNC, a, b, raw, l, c);
        case 50: return alir_bi_fmath(ALIR_F_OP_FMIN, a, b, raw, l, c);
        case 51: return alir_bi_fmath(ALIR_F_OP_FMAX, a, b, raw, l, c);
        case 52: return alir_bi_fmath(ALIR_F_OP_FMOD, a, b, raw, l, c);
        case 53: return alir_bi_fmath(ALIR_F_OP_SIN, a, b, raw, l, c);
        case 54: return alir_bi_fmath(ALIR_F_OP_COS, a, b, raw, l, c);
        case 55: return alir_bi_fmath(ALIR_F_OP_ATAN2, a, b, raw, l, c);
        case 56: return alir_bi_fmath(ALIR_F_OP_EXP, a, b, raw, l, c);
        case 57: return alir_bi_fmath(ALIR_F_OP_LOG, a, b, raw, l, c);
        case 58: return alir_bi_fmath(ALIR_F_OP_POW, a, b, raw, l, c);
        case 59: return alir_bi_float_cetak(a, l, c);
        case 60: return alir_bi_float_cetak_tetap(a, b, l, c);
        case 61: return alir_bi_float_valid(a);
        case 62: return alir_bi_float_dari_teks(a, raw, l, c);
        default: return 0;
    }
}
