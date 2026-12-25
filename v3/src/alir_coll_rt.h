/* Inti runtime koleksi/daftar/perakit Alir v3.7 (ADR 0009/0017).
 * Satu implementasi untuk backend C hasil generate dan interpreter (FFI).
 * Handle = (generasi 39 bit << 24) | (indeks+1 24 bit); 0 tidak valid.
 * Buffer elemen di luar arena; fungsi status tanpa ketergantungan panic. */
#ifndef ALIR_COLL_RT_H
#define ALIR_COLL_RT_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef ALIR_UNUSED
#define ALIR_UNUSED __attribute__((unused))
#endif

#define ALIR_COLL_INT 1
#define ALIR_COLL_FLOAT 2
#define ALIR_COLL_PB 3

#define ALIR_COLL_OK 0
#define ALIR_COLL_STALE 1
#define ALIR_COLL_INDEX 2
#define ALIR_COLL_ALLOC 3
#define ALIR_COLL_RANGE 4
#define ALIR_COLL_INVALID 5

#define ALIR_COLL_IDX_BITS 24u
#define ALIR_COLL_IDX_MASK UINT64_C(0xffffff)
#define ALIR_COLL_GEN_MAX UINT64_C(0x7fffffffff)

typedef struct {
    void *data;
    int64_t len;
    int64_t cap;
    uint64_t gen;
    int64_t kind;
    int64_t active;
} AlirCollSlot;

static ALIR_UNUSED AlirCollSlot *alir_coll_slots;
static ALIR_UNUSED int64_t alir_coll_n;
static ALIR_UNUSED int64_t alir_coll_cap;
static ALIR_UNUSED uint64_t alir_coll_next_gen = 1;
static ALIR_UNUSED int64_t alir_coll_cur_bytes;
static ALIR_UNUSED int64_t alir_coll_peak_slots;
static ALIR_UNUSED int64_t alir_coll_peak_bytes;
static ALIR_UNUSED int alir_coll_poison;
static ALIR_UNUSED void (*alir_coll_mem_hook)(int64_t delta, int64_t l, int64_t c);

static ALIR_UNUSED int64_t alir_coll_esize(int64_t kind) {
    return kind == ALIR_COLL_PB ? 1 : 8;
}

static ALIR_UNUSED void alir_coll_hook(int64_t delta, int64_t l, int64_t c) {
    if (alir_coll_mem_hook != NULL) { alir_coll_mem_hook(delta, l, c); }
}

static ALIR_UNUSED void alir_coll_count(int64_t delta) {
    alir_coll_cur_bytes = alir_coll_cur_bytes + delta;
    if (alir_coll_cur_bytes < 0) { alir_coll_cur_bytes = 0; }
    if (alir_coll_cur_bytes > alir_coll_peak_bytes) {
        alir_coll_peak_bytes = alir_coll_cur_bytes;
    }
}

static ALIR_UNUSED int64_t alir_coll_encode(int64_t idx, uint64_t gen) {
    return (int64_t)((gen << ALIR_COLL_IDX_BITS) | (uint64_t)(idx + 1));
}

static ALIR_UNUSED int alir_coll_decode(int64_t h, int64_t *idx, uint64_t *gen) {
    uint64_t u;
    uint64_t lo;
    if (h <= 0) { return 0; }
    u = (uint64_t)h;
    lo = u & ALIR_COLL_IDX_MASK;
    if (lo == 0) { return 0; }
    *idx = (int64_t)lo - 1;
    *gen = u >> ALIR_COLL_IDX_BITS;
    if (*gen == 0) { return 0; }
    return 1;
}

static ALIR_UNUSED int alir_coll_lookup(int64_t h, int64_t kind, AlirCollSlot **sp) {
    int64_t idx = 0;
    uint64_t gen = 0;
    AlirCollSlot *s;
    if (!alir_coll_decode(h, &idx, &gen)) { return ALIR_COLL_STALE; }
    if (idx < 0 || idx >= alir_coll_n) { return ALIR_COLL_STALE; }
    s = &alir_coll_slots[idx];
    if (!s->active || s->gen != gen) { return ALIR_COLL_STALE; }
    if (kind != 0 && s->kind != kind) { return ALIR_COLL_INVALID; }
    *sp = s;
    return ALIR_COLL_OK;
}

static ALIR_UNUSED int alir_coll_ensure_slots(int64_t need, int64_t l, int64_t c) {
    int64_t nc;
    int64_t old;
    AlirCollSlot *np;
    if (need < 0 || need > (int64_t)ALIR_COLL_IDX_MASK) { return ALIR_COLL_ALLOC; }
    if (need <= alir_coll_cap) { return ALIR_COLL_OK; }
    old = alir_coll_cap;
    nc = old ? old : 16;
    while (nc < need) {
        if (nc > INT64_MAX / 2) { return ALIR_COLL_ALLOC; }
        nc = nc * 2;
    }
    if (nc > (int64_t)ALIR_COLL_IDX_MASK) { nc = (int64_t)ALIR_COLL_IDX_MASK; }
    if (nc < need) { return ALIR_COLL_ALLOC; }
    if ((uint64_t)nc > (uint64_t)SIZE_MAX / sizeof(AlirCollSlot)) {
        return ALIR_COLL_ALLOC;
    }
    {
        int64_t d = (nc - old) * (int64_t)sizeof(AlirCollSlot);
        alir_coll_hook(d, l, c);
        np = (AlirCollSlot *)realloc(alir_coll_slots, (size_t)nc * sizeof(AlirCollSlot));
        if (np == NULL) { alir_coll_hook(-d, l, c); return ALIR_COLL_ALLOC; }
    }
    alir_coll_slots = np;
    alir_coll_cap = nc;
    return ALIR_COLL_OK;
}

static ALIR_UNUSED int64_t alir_coll_calc_cap(int64_t kind, int64_t cap, int64_t need) {
    int64_t nc;
    if (need < 0) { return -1; }
    if (need <= cap) { return cap; }
    nc = cap ? cap : (kind == ALIR_COLL_PB ? 64 : 4);
    if (nc < 256) {
        while (nc < need) {
            if (nc > INT64_MAX / 2) { return -1; }
            nc = nc * 2;
        }
    } else {
        while (nc < need) {
            int64_t add = nc / 4 + 192;
            if (add < 1) { add = 1; }
            if (nc > INT64_MAX - add) { return -1; }
            nc = nc + add;
        }
    }
    if (nc > INT64_MAX / alir_coll_esize(kind)) { return -1; }
    return nc;
}

static ALIR_UNUSED int alir_coll_grow(AlirCollSlot *s, int64_t kind, int64_t need,
                                      int64_t l, int64_t c) {
    int64_t es = alir_coll_esize(kind);
    int64_t nc = alir_coll_calc_cap(kind, s->cap, need);
    void *np;
    if (nc < 0 || nc > INT64_MAX / es) { return ALIR_COLL_ALLOC; }
    if ((uint64_t)nc > (uint64_t)SIZE_MAX / (uint64_t)es) { return ALIR_COLL_ALLOC; }
    {
        int64_t d = (nc - s->cap) * es;
        alir_coll_hook(d, l, c);
        np = realloc(s->data, (size_t)nc * (size_t)es);
        if (np == NULL) { alir_coll_hook(-d, l, c); return ALIR_COLL_ALLOC; }
        alir_coll_count(d);
    }
    s->data = np;
    s->cap = nc;
    return ALIR_COLL_OK;
}

static ALIR_UNUSED int64_t alir_coll_new(int64_t kind, int64_t l, int64_t c, int *err) {
    int st;
    int64_t idx;
    int64_t h;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    if (kind != ALIR_COLL_INT && kind != ALIR_COLL_FLOAT && kind != ALIR_COLL_PB) {
        if (err != NULL) { *err = ALIR_COLL_INVALID; }
        return 0;
    }
    if (alir_coll_n >= (int64_t)ALIR_COLL_IDX_MASK ||
        alir_coll_next_gen > ALIR_COLL_GEN_MAX) {
        if (err != NULL) { *err = ALIR_COLL_ALLOC; }
        return 0;
    }
    st = alir_coll_ensure_slots(alir_coll_n + 1, l, c);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    idx = alir_coll_n;
    h = alir_coll_encode(idx, alir_coll_next_gen);
    alir_coll_next_gen = alir_coll_next_gen + 1;
    alir_coll_slots[idx].data = NULL;
    alir_coll_slots[idx].len = 0;
    alir_coll_slots[idx].cap = 0;
    alir_coll_slots[idx].gen = (uint64_t)(h >> ALIR_COLL_IDX_BITS);
    alir_coll_slots[idx].kind = kind;
    alir_coll_slots[idx].active = 1;
    alir_coll_n = idx + 1;
    if (alir_coll_n > alir_coll_peak_slots) { alir_coll_peak_slots = alir_coll_n; }
    return h;
}

static ALIR_UNUSED int64_t alir_coll_len(int64_t h, int64_t kind,
                                         int64_t l, int64_t c, int *err) {
    AlirCollSlot *s = NULL;
    int st;
    (void)l; (void)c;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    st = alir_coll_lookup(h, kind, &s);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    return s->len;
}

static ALIR_UNUSED int64_t alir_coll_push(int64_t h, int64_t kind, int64_t val,
                                          int64_t l, int64_t c, int *err) {
    AlirCollSlot *s = NULL;
    int st;
    int64_t es = alir_coll_esize(kind);
    if (err != NULL) { *err = ALIR_COLL_OK; }
    if (kind == ALIR_COLL_PB && (val < 0 || val > 255)) {
        if (err != NULL) { *err = ALIR_COLL_RANGE; }
        return 0;
    }
    st = alir_coll_lookup(h, kind, &s);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    if (s->len == s->cap) {
        if (s->len == INT64_MAX) {
            if (err != NULL) { *err = ALIR_COLL_ALLOC; }
            return 0;
        }
        st = alir_coll_grow(s, kind, s->len + 1, l, c);
        if (st != ALIR_COLL_OK) {
            if (err != NULL) { *err = st; }
            return 0;
        }
    }
    (void)es;
    if (kind == ALIR_COLL_PB) {
        ((unsigned char *)s->data)[s->len] = (unsigned char)val;
    } else {
        ((int64_t *)s->data)[s->len] = val;
    }
    s->len = s->len + 1;
    return s->len;
}

static ALIR_UNUSED int64_t alir_coll_get(int64_t h, int64_t kind, int64_t idx,
                                         int64_t l, int64_t c, int *err) {
    AlirCollSlot *s = NULL;
    int st;
    (void)l; (void)c;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    st = alir_coll_lookup(h, kind, &s);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    if (idx < 0 || idx >= s->len) {
        if (err != NULL) { *err = ALIR_COLL_INDEX; }
        return 0;
    }
    if (kind == ALIR_COLL_PB) {
        return (int64_t)((unsigned char *)s->data)[idx];
    }
    return ((int64_t *)s->data)[idx];
}

static ALIR_UNUSED int64_t alir_coll_set(int64_t h, int64_t kind, int64_t idx,
                                         int64_t val, int64_t l, int64_t c, int *err) {
    AlirCollSlot *s = NULL;
    int st;
    (void)l; (void)c;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    if (kind == ALIR_COLL_PB && (val < 0 || val > 255)) {
        if (err != NULL) { *err = ALIR_COLL_RANGE; }
        return 0;
    }
    st = alir_coll_lookup(h, kind, &s);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    if (idx < 0 || idx >= s->len) {
        if (err != NULL) { *err = ALIR_COLL_INDEX; }
        return 0;
    }
    if (kind == ALIR_COLL_PB) {
        ((unsigned char *)s->data)[idx] = (unsigned char)val;
    } else {
        ((int64_t *)s->data)[idx] = val;
    }
    return val;
}

static ALIR_UNUSED int alir_coll_release_slot(AlirCollSlot *s, int64_t kind,
                                              int64_t l, int64_t c) {
    int64_t es = alir_coll_esize(s->kind != 0 ? s->kind : kind);
    int64_t bytes = s->cap * es;
    if (s->data != NULL) {
        if (alir_coll_poison && bytes > 0) {
            memset(s->data, 0xA5, (size_t)bytes);
        }
        if (bytes > 0) {
            alir_coll_hook(-bytes, l, c);
            alir_coll_count(-bytes);
        }
        free(s->data);
    }
    s->data = NULL;
    s->len = 0;
    s->cap = 0;
    s->active = 0;
    return (int)ALIR_COLL_OK;
}

static ALIR_UNUSED int64_t alir_coll_free(int64_t h, int64_t kind,
                                          int64_t l, int64_t c, int *err) {
    AlirCollSlot *s = NULL;
    int st;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    st = alir_coll_lookup(h, kind, &s);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    alir_coll_release_slot(s, kind, l, c);
    return 0;
}

static ALIR_UNUSED int64_t alir_coll_append_bytes(int64_t h, const void *src,
                                                  int64_t n, int64_t l, int64_t c,
                                                  int *err) {
    AlirCollSlot *s = NULL;
    int st;
    int64_t need;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    if (n < 0 || (n > 0 && src == NULL)) {
        if (err != NULL) { *err = ALIR_COLL_RANGE; }
        return 0;
    }
    st = alir_coll_lookup(h, ALIR_COLL_PB, &s);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    if (n > INT64_MAX - s->len) {
        if (err != NULL) { *err = ALIR_COLL_ALLOC; }
        return 0;
    }
    need = s->len + n;
    if (need > s->cap) {
        st = alir_coll_grow(s, ALIR_COLL_PB, need, l, c);
        if (st != ALIR_COLL_OK) {
            if (err != NULL) { *err = st; }
            return 0;
        }
    }
    if (n > 0) {
        memcpy((unsigned char *)s->data + s->len, src, (size_t)n);
    }
    s->len = need;
    return s->len;
}

static ALIR_UNUSED int64_t alir_coll_read_bytes(int64_t h, int64_t off, void *dst,
                                                int64_t n, int64_t l, int64_t c,
                                                int *err) {
    AlirCollSlot *s = NULL;
    int st;
    (void)l; (void)c;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    if (off < 0 || n < 0 || (n > 0 && dst == NULL)) {
        if (err != NULL) { *err = ALIR_COLL_RANGE; }
        return 0;
    }
    st = alir_coll_lookup(h, ALIR_COLL_PB, &s);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    if (off > s->len || n > s->len - off) {
        if (err != NULL) { *err = ALIR_COLL_INDEX; }
        return 0;
    }
    if (n > 0) {
        memcpy(dst, (const unsigned char *)s->data + off, (size_t)n);
    }
    return n;
}

static ALIR_UNUSED int alir_coll_pb_data(int64_t h, const unsigned char **data,
                                         int64_t *len) {
    AlirCollSlot *s = NULL;
    int st = alir_coll_lookup(h, ALIR_COLL_PB, &s);
    if (st != ALIR_COLL_OK) { return st; }
    *data = (const unsigned char *)s->data;
    *len = s->len;
    return ALIR_COLL_OK;
}

static ALIR_UNUSED int64_t alir_coll_append_int(int64_t h, int64_t val,
                                                int64_t l, int64_t c, int *err) {
    char buf[32];
    int n = 0;
    int64_t v = val;
    char rev[32];
    int k = 0;
    int i = 0;
    int neg = 0;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    if (v == INT64_MIN) {
        static const char mn[] = "-9223372036854775808";
        return alir_coll_append_bytes(h, mn, 20, l, c, err);
    }
    if (v < 0) { neg = 1; v = -v; }
    if (v == 0) { rev[k++] = '0'; }
    while (v > 0) {
        rev[k++] = (char)('0' + (int)(v % 10));
        v = v / 10;
    }
    if (neg) { buf[n++] = '-'; }
    while (k > 0) {
        k = k - 1;
        buf[n++] = rev[k];
    }
    (void)i;
    return alir_coll_append_bytes(h, buf, (int64_t)n, l, c, err);
}

static ALIR_UNUSED int64_t alir_coll_pb_write_file(int64_t h, const void *path,
                                                   int64_t plen, int64_t l, int64_t c,
                                                   int *err) {
    const unsigned char *data = NULL;
    int64_t len = 0;
    const unsigned char *p = (const unsigned char *)path;
    char pbuf[8193];
    int64_t i;
    FILE *f;
    int st;
    if (err != NULL) { *err = ALIR_COLL_OK; }
    st = alir_coll_pb_data(h, &data, &len);
    if (st != ALIR_COLL_OK) {
        if (err != NULL) { *err = st; }
        return 0;
    }
    (void)l; (void)c;
    if (p == NULL || plen <= 0 || plen > 8192) { return -1; }
    for (i = 0; i < plen; i++) {
        if (p[i] == 0) { return -1; }
        pbuf[i] = (char)p[i];
    }
    pbuf[plen] = '\0';
    f = fopen(pbuf, "wb");
    if (f == NULL) { return -1; }
    if (len > 0) {
        if (fwrite(data, 1u, (size_t)len, f) != (size_t)len) {
            (void)fclose(f);
            return -1;
        }
    }
    if (fclose(f) != 0) { return -1; }
    return len;
}

static ALIR_UNUSED int64_t alir_coll_nslots(void) {
    return alir_coll_n;
}

static ALIR_UNUSED int64_t alir_coll_rewind(int64_t mark) {
    int64_t i;
    int64_t freed = 0;
    if (mark < 0) { mark = 0; }
    if (mark > alir_coll_n) { mark = alir_coll_n; }
    for (i = mark; i < alir_coll_n; i++) {
        AlirCollSlot *s = &alir_coll_slots[i];
        int64_t es = alir_coll_esize(s->kind);
        int64_t bytes = s->cap * es;
        if (s->active) {
            freed = freed + bytes;
            (void)alir_coll_release_slot(s, s->kind, 0, 0);
        }
        s->data = NULL;
        s->len = 0;
        s->cap = 0;
        s->kind = 0;
        s->gen = 0;
        s->active = 0;
    }
    alir_coll_n = mark;
    return freed;
}

static ALIR_UNUSED void alir_coll_set_poison(int on) {
    alir_coll_poison = on != 0 ? 1 : 0;
}

static ALIR_UNUSED void alir_coll_set_mem_hook(void (*fn)(int64_t, int64_t, int64_t)) {
    alir_coll_mem_hook = fn;
}

static ALIR_UNUSED void alir_coll_put64(void *out, int64_t v) {
    if (out != NULL) { memcpy(out, &v, sizeof(v)); }
}

__attribute__((used)) static int64_t ffi_coll(int64_t op, int64_t h, int64_t a, int64_t b, void *out) {
    int err = ALIR_COLL_OK;
    int64_t r = 0;
    int64_t act = op / 10;
    int64_t kind = op % 10;
    if (act == 1) {
        r = alir_coll_new(kind, a, b, &err);
    } else if (act == 2) {
        r = alir_coll_push(h, kind, a, b, 0, &err);
    } else if (act == 3) {
        r = alir_coll_get(h, kind, a, b, 0, &err);
    } else if (act == 4) {
        r = alir_coll_set(h, kind, a, b, 0, 0, &err);
    } else if (act == 5) {
        r = alir_coll_len(h, kind, b, 0, &err);
    } else if (act == 6) {
        r = alir_coll_free(h, kind, b, 0, &err);
    } else if (act == 7 && kind == ALIR_COLL_PB) {
        r = alir_coll_append_int(h, a, b, 0, &err);
    } else {
        err = ALIR_COLL_INVALID;
    }
    alir_coll_put64(out, r);
    return (int64_t)err;
}

__attribute__((used)) static int64_t ffi_coll_append(int64_t h, const void *src, int64_t n,
                                           void *out) {
    int err = ALIR_COLL_OK;
    int64_t r = alir_coll_append_bytes(h, src, n, 0, 0, &err);
    alir_coll_put64(out, r);
    return (int64_t)err;
}

__attribute__((used)) static int64_t ffi_coll_read(int64_t h, int64_t off, void *dst,
                                         int64_t n, void *out) {
    int err = ALIR_COLL_OK;
    int64_t r = alir_coll_read_bytes(h, off, dst, n, 0, 0, &err);
    alir_coll_put64(out, r);
    return (int64_t)err;
}

__attribute__((used)) static int64_t ffi_coll_pb_write(int64_t h, const void *path,
                                             int64_t plen, void *out) {
    int err = ALIR_COLL_OK;
    int64_t r = alir_coll_pb_write_file(h, path, plen, 0, 0, &err);
    alir_coll_put64(out, r);
    return (int64_t)err;
}

#endif
