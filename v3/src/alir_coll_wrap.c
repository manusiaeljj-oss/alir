/* Wrapper runtime koleksi/perakit untuk C hasil generate Alir v3.7. */
static void alir_coll_rt_mem(int64_t delta, int64_t l, int64_t c) {
    if (delta >= 0) { alir_mem_add(delta, l, c); }
    else { alir_mem_sub(-delta); }
}
static ALIR_UNUSED void alir_coll_rt_init(void) {
    alir_coll_set_mem_hook(alir_coll_rt_mem);
    alir_coll_set_poison((int)alir_poison_on);
}
static ALIR_UNUSED void alir_coll_panic_st(int st, int64_t l, int64_t c) {
    if (st == ALIR_COLL_OK) { return; }
    if (st == ALIR_COLL_STALE) { alir_panic(9, l, c); }
    else if (st == ALIR_COLL_INDEX) { alir_panic(4, l, c); }
    else if (st == ALIR_COLL_ALLOC) { alir_panic(7, l, c); }
    else if (st == ALIR_COLL_RANGE) { alir_panic(5, l, c); }
    else { alir_panic(6, l, c); }
}
/* Bid: 21 baru_int,22 dorong,23 panjang,24 ambil,25 ubah,26 bebas;
 * 66-69 daftar_f_*; 70 pb_baru,71 tambah_teks,72 tambah_int,73 tambah_float,
 * 74 tambah_byte,75 pb_panjang,76 pb_ke_teks,77 pb_tulis_file,78 pb_bebas. */
static ALIR_UNUSED int64_t alir_bi_ext_op(int64_t bid, int64_t a, int64_t b,
                                          int64_t c, int64_t l, int64_t col) {
    int err = ALIR_COLL_OK;
    int64_t r = 0;
    if (bid == 21) { r = alir_coll_new(ALIR_COLL_INT, l, col, &err); }
    else if (bid == 66) { r = alir_coll_new(ALIR_COLL_FLOAT, l, col, &err); }
    else if (bid == 70) { r = alir_coll_new(ALIR_COLL_PB, l, col, &err); }
    else if (bid == 22) {
        (void)alir_coll_push(a, ALIR_COLL_INT, b, l, col, &err);
        alir_coll_panic_st(err, l, col);
        return b;
    } else if (bid == 67) {
        (void)alir_coll_push(a, ALIR_COLL_FLOAT, b, l, col, &err);
        alir_coll_panic_st(err, l, col);
        return b;
    } else if (bid == 24) { r = alir_coll_get(a, ALIR_COLL_INT, b, l, col, &err); }
    else if (bid == 68) { r = alir_coll_get(a, ALIR_COLL_FLOAT, b, l, col, &err); }
    else if (bid == 25) { r = alir_coll_set(a, ALIR_COLL_INT, b, c, l, col, &err); }
    else if (bid == 69) { r = alir_coll_set(a, ALIR_COLL_FLOAT, b, c, l, col, &err); }
    else if (bid == 23) { r = alir_coll_len(a, 0, l, col, &err); }
    else if (bid == 26) { (void)alir_coll_free(a, 0, l, col, &err); r = 0; }
    else if (bid == 71) {
        int64_t n = alir_slen(b);
        const unsigned char *p = (const unsigned char *)"";
        if (n > 0) { p = alir_sbytes + alir_sinfo[b * 2]; }
        r = alir_coll_append_bytes(a, p, n, l, col, &err);
    } else if (bid == 72) {
        r = alir_coll_append_int(a, b, l, col, &err);
    } else if (bid == 73) {
        char buf[600];
        int n;
        if (c < 0 || c > 17) { alir_panic(6, l, col); }
        n = alir_f_fmt_fixed(b, c, buf, (int64_t)sizeof(buf));
        if (n < 0) { alir_panic(6, l, col); }
        r = alir_coll_append_bytes(a, buf, (int64_t)n, l, col, &err);
    } else if (bid == 74) {
        r = alir_coll_push(a, ALIR_COLL_PB, b, l, col, &err);
    } else if (bid == 75) {
        r = alir_coll_len(a, ALIR_COLL_PB, l, col, &err);
    } else if (bid == 76) {
        const unsigned char *data = NULL;
        int64_t len = 0;
        err = alir_coll_pb_data(a, &data, &len);
        if (err == ALIR_COLL_OK) {
            if (data == NULL) { data = (const unsigned char *)""; }
            r = alir_snew(data, len, l, col);
        }
    } else if (bid == 77) {
        char path[8193];
        int64_t plen = alir_slen(a);
        int64_t i;
        if (plen <= 0 || plen > 8192) { return -1; }
        for (i = 0; i < plen; i++) {
            int64_t ch = alir_sbyte(a, i);
            if (ch == 0) { return -1; }
            path[i] = (char)ch;
        }
        r = alir_coll_pb_write_file(b, path, plen, l, col, &err);
    } else if (bid == 78) {
        (void)alir_coll_free(a, ALIR_COLL_PB, l, col, &err);
        r = 0;
    } else {
        err = ALIR_COLL_INVALID;
    }
    alir_coll_panic_st(err, l, col);
    return r;
}
