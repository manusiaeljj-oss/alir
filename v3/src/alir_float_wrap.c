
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
