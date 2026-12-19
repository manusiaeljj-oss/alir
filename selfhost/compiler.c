#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ALIR_META_INIT_CAP 256u
typedef struct {
    uintptr_t key;
    int64_t size;
    unsigned char kind;
} alir_meta_entry;
static alir_meta_entry *alir_meta_slots;
static size_t alir_meta_cap;
static size_t alir_meta_used;

static inline size_t alir_meta_hash(uintptr_t key) {
    uint64_t value = (uint64_t)key;
    value ^= value >> 33;
    value *= UINT64_C(0xff51afd7ed558ccd);
    value ^= value >> 33;
    value *= UINT64_C(0xc4ceb9fe1a85ec53);
    value ^= value >> 33;
    return (size_t)value;
}

static inline size_t alir_meta_find(alir_meta_entry *slots, size_t cap, uintptr_t key) {
    size_t index = alir_meta_hash(key) & (cap - 1u);
    while (slots[index].kind != 0 && slots[index].key != key) {
        index = (index + 1u) & (cap - 1u);
    }
    return index;
}

static inline void alir_meta_grow(void) {
    alir_meta_entry *slots;
    size_t cap;
    size_t i;
    if (alir_meta_cap > SIZE_MAX / 2u) {
        fprintf(stderr, "alir: tabel alokasi terlalu besar\n");
        exit(1);
    }
    cap = alir_meta_cap == 0 ? ALIR_META_INIT_CAP : alir_meta_cap * 2u;
    slots = (alir_meta_entry *)calloc(cap, sizeof(alir_meta_entry));
    if (slots == NULL) {
        fprintf(stderr, "alir: tabel alokasi gagal tumbuh\n");
        exit(1);
    }
    for (i = 0; i < alir_meta_cap; i++) {
        if (alir_meta_slots[i].kind != 0) {
            size_t target = alir_meta_find(slots, cap, alir_meta_slots[i].key);
            slots[target] = alir_meta_slots[i];
        }
    }
    free(alir_meta_slots);
    alir_meta_slots = slots;
    alir_meta_cap = cap;
}

static inline void alir_meta_set(uintptr_t key, int64_t size, unsigned char kind) {
    size_t index;
    if (alir_meta_cap == 0 || alir_meta_used + 1u > (alir_meta_cap / 4u) * 3u) {
        alir_meta_grow();
    }
    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);
    if (alir_meta_slots[index].kind == 0) {
        alir_meta_slots[index].key = key;
        alir_meta_used += 1u;
    }
    alir_meta_slots[index].size = size;
    alir_meta_slots[index].kind = kind;
}

static inline alir_meta_entry *alir_meta_lookup(uintptr_t key) {
    size_t index;
    if (alir_meta_cap == 0) {
        return NULL;
    }
    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);
    if (alir_meta_slots[index].kind == 0) {
        return NULL;
    }
    return &alir_meta_slots[index];
}

static inline int64_t alir_idx(int64_t index, int64_t size) {
    if (index < 0 || index >= size) {
        fprintf(stderr, "alir: index out of range\n");
        exit(1);
    }
    return index;
}

static inline __attribute__((always_inline)) const char *alir_teks_check_len(const char *text, const char *who, size_t *length) {
    alir_meta_entry *entry;
    if (text == NULL) {
        fprintf(stderr, "alir: %s on null text\n", who);
        exit(1);
    }
    entry = alir_meta_lookup((uintptr_t)text);
    if (entry != NULL) {
        if (entry->kind == 4) {
            fprintf(stderr, "alir: %s on freed text\n", who);
            exit(1);
        }
        if (entry->kind != 3) {
            fprintf(stderr, "alir: %s on invalid text\n", who);
            exit(1);
        }
        *length = (size_t)entry->size;
    } else {
        *length = strlen(text);
    }
    return text;
}

static inline const char *alir_teks_check(const char *text, const char *who) {
    alir_meta_entry *entry;
    if (text == NULL) {
        fprintf(stderr, "alir: %s on null text\n", who);
        exit(1);
    }
    entry = alir_meta_lookup((uintptr_t)text);
    if (entry != NULL) {
        if (entry->kind == 4) {
            fprintf(stderr, "alir: %s on freed text\n", who);
            exit(1);
        }
        if (entry->kind != 3) {
            fprintf(stderr, "alir: %s on invalid text\n", who);
            exit(1);
        }
    }
    return text;
}

static inline int64_t alir_teks_panjang(const char *text) {
    size_t length;
    (void)alir_teks_check_len(text, "panjang", &length);
    return (int64_t)length;
}

static inline int64_t alir_byte_teks(const char *text, int64_t index) {
    size_t length;
    text = alir_teks_check_len(text, "byte_teks", &length);
    if (index < 0 || (uint64_t)index >= (uint64_t)length) {
        fprintf(stderr, "alir: byte_teks out of range\n");
        exit(1);
    }
    return (int64_t)(unsigned char)text[index];
}

static inline int64_t alir_teks_eq(const char *a, const char *b) {
    size_t la;
    size_t lb;
    a = alir_teks_check_len(a, "teks_eq", &la);
    b = alir_teks_check_len(b, "teks_eq", &lb);
    if (la != lb) {
        return 0;
    }
    return (la == 0 || memcmp(a, b, la) == 0) ? 1 : 0;
}

static inline int64_t alir_alokasi_teks(int64_t n) {
    char *memory;
    if (n < 0) {
        fprintf(stderr, "alir: alokasi_teks ukuran negatif\n");
        exit(1);
    }
    if ((uint64_t)n > (uint64_t)SIZE_MAX - 1u) {
        fprintf(stderr, "alir: alokasi_teks gagal\n");
        exit(1);
    }
    memory = (char *)malloc((size_t)n + 1u);
    if (memory == NULL) {
        fprintf(stderr, "alir: alokasi_teks gagal\n");
        exit(1);
    }
    memset(memory, 0, (size_t)n + 1u);
    alir_meta_set((uintptr_t)memory, 0, 3);
    return (int64_t)(intptr_t)memory;
}

static inline const char *alir_teks_salin(const char *text) {
    size_t length;
    char *copy;
    text = alir_teks_check_len(text, "teks_salin", &length);
    copy = (char *)malloc(length + 1u);
    if (copy == NULL) {
        fprintf(stderr, "alir: teks_salin gagal\n");
        exit(1);
    }
    memcpy(copy, text, length + 1u);
    alir_meta_set((uintptr_t)copy, (int64_t)length, 3);
    return copy;
}

static inline const char *alir_teks_gabung(const char *a, const char *b) {
    size_t la;
    size_t lb;
    char *joined;
    a = alir_teks_check_len(a, "teks_gabung", &la);
    b = alir_teks_check_len(b, "teks_gabung", &lb);
    if (la > SIZE_MAX - lb - 1u) {
        fprintf(stderr, "alir: teks_gabung gagal\n");
        exit(1);
    }
    joined = (char *)malloc(la + lb + 1u);
    if (joined == NULL) {
        fprintf(stderr, "alir: teks_gabung gagal\n");
        exit(1);
    }
    memcpy(joined, a, la);
    memcpy(joined + la, b, lb + 1u);
    alir_meta_set((uintptr_t)joined, (int64_t)(la + lb), 3);
    return joined;
}

static inline int64_t alir_bebas_teks(int64_t *slot) {
    const char *text;
    alir_meta_entry *entry;
    if (slot == NULL || *slot == 0) {
        fprintf(stderr, "alir: bebas_teks on null text\n");
        exit(1);
    }
    text = (const char *)(intptr_t)(*slot);
    entry = alir_meta_lookup((uintptr_t)text);
    if (entry == NULL) {
        fprintf(stderr, "alir: bebas_teks on non-heap text\n");
        exit(1);
    }
    if (entry->kind == 4) {
        fprintf(stderr, "alir: bebas_teks on freed text\n");
        exit(1);
    }
    if (entry->kind != 3) {
        fprintf(stderr, "alir: bebas_teks on invalid text\n");
        exit(1);
    }
    free((void *)text);
    entry->kind = 4;
    entry->size = 0;
    *slot = 0;
    return 0;
}

static inline void *alir_alok(int64_t n) {
    void *p;
    if (n < 0 || (uint64_t)n > (uint64_t)SIZE_MAX) {
        fprintf(stderr, "alir: alok ukuran tidak valid\n");
        exit(1);
    }
    p = calloc(1u, n == 0 ? 1u : (size_t)n);
    if (p == NULL) {
        fprintf(stderr, "alir: alok gagal\n");
        exit(1);
    }
    alir_meta_set((uintptr_t)p, n, 1);
    return p;
}

static inline int64_t alir_bebas(void **slot) {
    alir_meta_entry *entry;
    if (slot == NULL || *slot == NULL) {
        fprintf(stderr, "alir: bebas pada pointer kosong\n");
        exit(1);
    }
    entry = alir_meta_lookup((uintptr_t)(*slot));
    if (entry == NULL) {
        fprintf(stderr, "alir: bebas pada pointer tidak dikenal\n");
        exit(1);
    }
    if (entry->kind == 2) {
        fprintf(stderr, "alir: bebas pada pointer yang sudah dibebaskan\n");
        exit(1);
    }
    if (entry->kind != 1) {
        fprintf(stderr, "alir: bebas pada pointer tidak dikenal\n");
        exit(1);
    }
    free(*slot);
    entry->kind = 2;
    entry->size = 0;
    *slot = NULL;
    return 0;
}

static __attribute__((noinline, unused)) int64_t alir_ptr_set(void *p, int64_t off, int64_t value) {
    alir_meta_entry *entry;
    if (p == NULL || off < 0 || value < 0 || value > 255) {
        fprintf(stderr, "alir: ptr_set di luar batas\n");
        exit(1);
    }
    entry = alir_meta_lookup((uintptr_t)p);
    if (entry == NULL || entry->kind != 1) {
        if (entry != NULL && entry->kind == 2) {
            fprintf(stderr, "alir: ptr_set pada pointer yang sudah dibebaskan\n");
        } else {
            fprintf(stderr, "alir: ptr_set pada pointer tidak dikenal\n");
        }
        exit(1);
    }
    if (off >= entry->size) {
        fprintf(stderr, "alir: ptr_set di luar batas\n");
        exit(1);
    }
    ((unsigned char *)p)[off] = (unsigned char)value;
    return value;
}

static __attribute__((noinline, unused)) int64_t alir_ptr_byte(void *p, int64_t off) {
    alir_meta_entry *entry;
    if (p == NULL || off < 0) {
        fprintf(stderr, "alir: ptr_byte di luar batas\n");
        exit(1);
    }
    entry = alir_meta_lookup((uintptr_t)p);
    if (entry == NULL || entry->kind != 1) {
        if (entry != NULL && entry->kind == 2) {
            fprintf(stderr, "alir: ptr_byte pada pointer yang sudah dibebaskan\n");
        } else {
            fprintf(stderr, "alir: ptr_byte pada pointer tidak dikenal\n");
        }
        exit(1);
    }
    if (off >= entry->size) {
        fprintf(stderr, "alir: ptr_byte di luar batas\n");
        exit(1);
    }
    return (int64_t)((unsigned char *)p)[off];
}

typedef struct { int64_t *data; int64_t len; int64_t cap; } alir_daftar;
static inline void *alir_daftar_baru(void) {
    alir_daftar *d = (alir_daftar *)calloc(1u, sizeof(alir_daftar));
    if (d == NULL) { fprintf(stderr, "alir: daftar_baru gagal\n"); exit(1); }
    alir_meta_set((uintptr_t)d, 0, 5);
    return (void *)d;
}
static inline alir_daftar *alir_daftar_check(void *h) {
    alir_meta_entry *entry;
    if (h == NULL) { fprintf(stderr, "alir: daftar kosong\n"); exit(1); }
    entry = alir_meta_lookup((uintptr_t)h);
    if (entry == NULL || entry->kind != 5) {
        if (entry != NULL && entry->kind == 6) {
            fprintf(stderr, "alir: daftar sudah dibebaskan\n");
        } else {
            fprintf(stderr, "alir: daftar tidak dikenal\n");
        }
        exit(1);
    }
    return (alir_daftar *)h;
}
static inline int64_t alir_daftar_dorong(void *h, int64_t v) {
    alir_daftar *d = alir_daftar_check(h);
    if (d->len == d->cap) {
        int64_t nc = d->cap == 0 ? 4 : d->cap * 2;
        int64_t *nd;
        if (nc < d->cap || (uint64_t)nc > SIZE_MAX / sizeof(int64_t)) { fprintf(stderr, "alir: daftar terlalu besar\n"); exit(1); }
        nd = (int64_t *)realloc(d->data, (size_t)nc * sizeof(int64_t));
        if (nd == NULL) { fprintf(stderr, "alir: daftar gagal tumbuh\n"); exit(1); }
        d->data = nd; d->cap = nc;
    }
    d->data[d->len++] = v; return v;
}
static inline int64_t alir_daftar_panjang(void *h) {
    alir_daftar *d = alir_daftar_check(h);
    return d->len;
}
static inline int64_t alir_daftar_ambil(void *h, int64_t i) {
    alir_daftar *d = alir_daftar_check(h);
    if (i < 0 || i >= d->len) { fprintf(stderr, "alir: indeks daftar di luar batas\n"); exit(1); }
    return d->data[i];
}
static inline int64_t alir_daftar_ubah(void *h, int64_t i, int64_t v) {
    alir_daftar *d = alir_daftar_check(h);
    if (i < 0 || i >= d->len) { fprintf(stderr, "alir: indeks daftar di luar batas\n"); exit(1); }
    d->data[i] = v; return v;
}
static inline int64_t alir_daftar_bebas(void **slot) {
    alir_daftar *d;
    alir_meta_entry *entry;
    if (slot == NULL || *slot == NULL) { fprintf(stderr, "alir: daftar_bebas pada daftar kosong\n"); exit(1); }
    entry = alir_meta_lookup((uintptr_t)(*slot));
    if (entry == NULL || entry->kind != 5) {
        if (entry != NULL && entry->kind == 6) {
            fprintf(stderr, "alir: daftar_bebas pada daftar yang sudah dibebaskan\n");
        } else {
            fprintf(stderr, "alir: daftar_bebas pada daftar tidak dikenal\n");
        }
        exit(1);
    }
    d = (alir_daftar *)(*slot); free(d->data); free(d); entry->kind = 6; entry->size = 0; *slot = NULL; return 0;
}

static inline const char *alir_teks_dari_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t array_size) {
    char *memory;
    int64_t i;
    if (buffer == NULL || start < 0 || length < 0 || start > array_size || length > array_size - start) {
        fprintf(stderr, "alir: teks_dari_arr di luar batas\n");
        exit(1);
    }
    if ((uint64_t)length > (uint64_t)SIZE_MAX - 1u) {
        fprintf(stderr, "alir: teks_dari_arr gagal\n");
        exit(1);
    }
    memory = (char *)malloc((size_t)length + 1u);
    if (memory == NULL) {
        fprintf(stderr, "alir: teks_dari_arr gagal\n");
        exit(1);
    }
    for (i = 0; i < length; i++) {
        int64_t value = buffer[start + i];
        if (value < 0 || value > 255) {
            fprintf(stderr, "alir: teks_dari_arr bukan byte\n");
            exit(1);
        }
        memory[i] = (char)value;
    }
    memory[length] = '\0';
    alir_meta_set((uintptr_t)memory, length, 3);
    return memory;
}

static inline int64_t alir_tulis_byte(int64_t value) {
    if (value < 0 || value > 255) {
        fprintf(stderr, "alir: tulis_byte out of range\n");
        exit(1);
    }
    return (int64_t)fputc((int)value, stdout);
}

static inline int64_t alir_keluar(int64_t code) {
    if (code < 0 || code > 255) {
        fprintf(stderr, "alir: keluar out of range\n");
        exit(1);
    }
    exit((int)code);
}

static inline int64_t alir_addsub(int64_t a, int64_t op, int64_t b) {
    int64_t result;
    if (op == 0) {
        if (__builtin_add_overflow(a, b, &result)) {
            fprintf(stderr, "alir: integer overflow\n");
            exit(1);
        }
        return result;
    }
    if (__builtin_sub_overflow(a, b, &result)) {
        fprintf(stderr, "alir: integer overflow\n");
        exit(1);
    }
    return result;
}

static inline int64_t alir_muldivmod(int64_t a, int64_t op, int64_t b) {
    int64_t result;
    if (op == 0) {
        if (__builtin_mul_overflow(a, b, &result)) {
            fprintf(stderr, "alir: integer overflow\n");
            exit(1);
        }
        return result;
    }
    if (b == 0) {
        if (op == 1) {
            fprintf(stderr, "alir: division by zero\n");
        } else {
            fprintf(stderr, "alir: modulo by zero\n");
        }
        exit(1);
    }
    if (a == INT64_MIN && b == -1) {
        fprintf(stderr, "alir: integer overflow\n");
        exit(1);
    }
    if (op == 1) {
        return a / b;
    }
    return a % b;
}

static inline int64_t alir_neg(int64_t value) {
    if (value == INT64_MIN) {
        fprintf(stderr, "alir: integer overflow\n");
        exit(1);
    }
    return -value;
}

static int alir_argc;
static char **alir_argv;

static int64_t alir_arg(int64_t index) {
    if (index < 0 || index >= (int64_t)alir_argc) {
        return (int64_t)(intptr_t)"";
    }
    return (int64_t)(intptr_t)alir_argv[index];
}

static int64_t alir_baca_file(int64_t path, int64_t *buffer, int64_t capacity, int64_t array_size) {
    FILE *file;
    const char *path_text;
    size_t path_len;
    unsigned char chunk[4096];
    int64_t count = 0;
    size_t got;
    size_t k;
    if ((const char *)(intptr_t)path == NULL || buffer == NULL || capacity < 0 || capacity > array_size) {
        return -1;
    }
    path_text = alir_teks_check_len((const char *)(intptr_t)path, "baca_file", &path_len);
    if (strlen(path_text) != path_len) {
        return -1;
    }
    file = fopen(path_text, "rb");
    if (file == NULL) {
        return -1;
    }
    while ((got = fread(chunk, 1u, sizeof(chunk), file)) > 0) {
        if ((uint64_t)got > (uint64_t)(capacity - count)) {
            fclose(file);
            return -1;
        }
        for (k = 0; k < got; k++) {
            buffer[count] = (int64_t)chunk[k];
            count++;
        }
    }
    if (ferror(file)) {
        fclose(file);
        return -1;
    }
    fclose(file);
    return count;
}

static void alir_tulis_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t capacity) {
    unsigned char chunk[4096];
    int64_t i;
    int64_t n;
    int64_t k;
    if (buffer == NULL || start < 0 || length < 0 || start > capacity || length > capacity - start) {
        fprintf(stderr, "alir: tulis_arr out of range\n");
        exit(1);
    }
    i = 0;
    while (i < length) {
        n = length - i;
        if (n > 4096) {
            n = 4096;
        }
        for (k = 0; k < n; k++) {
            chunk[k] = (unsigned char)buffer[start + i + k];
        }
        (void)fwrite(chunk, 1u, (size_t)n, stdout);
        i = i + n;
    }
}

int64_t u_emit_char(int64_t u_c);
int64_t u_emit_text(int64_t u_s);
int64_t u_emit_int(int64_t u_value);
int64_t u_emit_op(int64_t u_op);
int64_t u_skip_ws(void);
int64_t u_match_word(int64_t u_word);
int64_t u_match_arrow(void);
int64_t u_read_int(void);
int64_t u_read_op(void);
int64_t u_parse_stages(void);
int64_t u_compile_pipeline(void);
int64_t u_is_pipeline(void);
int64_t u_fail(int64_t u_message);
int64_t u_is_letter(int64_t u_c);
int64_t u_is_digit(int64_t u_c);
int64_t u_push_tok(int64_t u_kind, int64_t u_value, int64_t u_off, int64_t u_length);
int64_t u_text_eq(int64_t u_off, int64_t u_length, int64_t u_literal);
int64_t u_kw_kind(int64_t u_off, int64_t u_length);
int64_t u_lex_string(void);
int64_t u_lex_all(void);
int64_t u_outc(int64_t u_c);
int64_t u_cap_push(void);
int64_t u_cap_pop(void);
int64_t u_cap_emit(int64_t u_base, int64_t u_length);
int64_t u_oadd(int64_t u_c);
int64_t u_outs(int64_t u_s);
int64_t u_oadds(int64_t u_s);
int64_t u_outn(int64_t u_value);
int64_t u_outnum(int64_t u_value);
int64_t u_span_has_call(int64_t u_start, int64_t u_end);
int64_t u_expr_has_call_here(void);
int64_t u_emit_seq_var(int64_t u_id, int64_t u_idx);
int64_t u_emit_arith_seq(int64_t u_level, int64_t u_count, int64_t u_mul);
int64_t u_outtok(int64_t u_idx);
int64_t u_outraw(int64_t u_idx);
int64_t u_emit_string_at(int64_t u_idx);
int64_t u_is_name(int64_t u_idx, int64_t u_literal);
int64_t u_token_text_equal(int64_t u_a, int64_t u_b);
int64_t u_array_size_of(int64_t u_name_idx);
int64_t u_struct_slot(int64_t u_name_idx);
int64_t u_struct_field_slot(int64_t u_sid, int64_t u_field_idx);
int64_t u_enum_slot(int64_t u_name_idx);
int64_t u_enum_variant_slot(int64_t u_eid, int64_t u_tok_idx);
int64_t u_variant_enum(int64_t u_tok_idx);
int64_t u_is_array_type(int64_t u_ty);
int64_t u_array_element_type(int64_t u_ty);
int64_t u_emit_c_type(int64_t u_ty);
int64_t u_parse_type(void);
int64_t u_lookup_sym(int64_t u_idx);
int64_t u_is_builtin_name(int64_t u_idx);
int64_t u_is_c_reserved_name(int64_t u_idx);
int64_t u_bind_sym(int64_t u_idx, int64_t u_ty);
int64_t u_enter_scope(void);
int64_t u_leave_scope(void);
int64_t u_fn_slot(int64_t u_idx);
int64_t u_fn_register(int64_t u_name_idx, int64_t u_ret, int64_t u_np);
int64_t u_need_int(int64_t u_what);
int64_t u_need_teks(int64_t u_what);
int64_t u_need_array(int64_t u_what);
int64_t u_need_bool(int64_t u_what);
int64_t u_need_ptr(int64_t u_what);
int64_t u_need_daftar(int64_t u_what);
int64_t u_need_cond(int64_t u_what);
int64_t u_li_scan(int64_t u_p);
int64_t u_cc_primary(int64_t u_p);
int64_t u_cc_expr(int64_t u_p);
int64_t u_check_static_index(int64_t u_name_idx, int64_t u_size);
int64_t u_rng_slot(int64_t u_idx);
int64_t u_rng_clear(void);
int64_t u_rng_set(int64_t u_idx, int64_t u_value);
int64_t u_rng_unset(int64_t u_idx);
int64_t u_rng_get(int64_t u_idx);
int64_t u_rng_const_until(int64_t u_start, int64_t u_terminator);
int64_t u_lp_drop(int64_t u_idx);
int64_t u_iv_edge(void);
int64_t u_iv_add(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi);
int64_t u_iv_sub(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi);
int64_t u_iv_mul(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi);
int64_t u_iv_div(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi);
int64_t u_iv_mod(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi);
int64_t u_iv_ident(int64_t u_tok);
int64_t u_iv_primary(int64_t u_p);
int64_t u_iv_expr(int64_t u_p);
int64_t u_iv_safe(int64_t u_start, int64_t u_size);
int64_t u_body_open_after(int64_t u_p);
int64_t u_body_safe_for_tracking(int64_t u_open, int64_t u_v, int64_t u_b, int64_t u_desc);
int64_t u_lp_enter(void);
int64_t u_guard_take(int64_t u_p);
int64_t u_cond_has_top_or(int64_t u_start);
int64_t u_lp_guard_push(void);
int64_t u_advance(void);
int64_t u_expect(int64_t u_kind);
int64_t u_scan_call(int64_t u_start);
int64_t u_emit_call(int64_t u_idx);
int64_t u_emit_call_body(int64_t u_idx);
int64_t u_emit_primary(void);
int64_t u_emit_postfix(void);
int64_t u_emit_unary(void);
int64_t u_emit_mul(void);
int64_t u_emit_add(void);
int64_t u_emit_rel(void);
int64_t u_emit_eq(void);
int64_t u_emit_and(void);
int64_t u_emit_or(void);
int64_t u_emit_expr(void);
int64_t u_counter_step(void);
int64_t u_emit_stmt(void);
int64_t u_emit_block_body(void);
int64_t u_emit_if(void);
int64_t u_emit_while(void);
int64_t u_itgt_reset(void);
int64_t u_itgt_char(int64_t u_c);
int64_t u_itgt_text(int64_t u_s);
int64_t u_itgt_raw(int64_t u_idx);
int64_t u_itgt_tok(int64_t u_idx);
int64_t u_itgt_num(int64_t u_value);
int64_t u_itgt_emit(void);
int64_t u_init_value(int64_t u_ty);
int64_t u_init_array(int64_t u_ty, int64_t u_size);
int64_t u_emit_state_decl(int64_t u_top);
int64_t u_emit_top_state(void);
int64_t u_parse_signature(int64_t u_mode);
int64_t u_emit_function(void);
int64_t u_scan_enums(void);
int64_t u_scan_structs(void);
int64_t u_scan_prototypes(void);
int64_t u_prescan_globals(void);
int64_t u_skip_struct(void);
int64_t u_skip_extern_decl(void);
int64_t u_valid_include(int64_t u_idx);
int64_t u_emit_program(void);
int64_t u_copy_pre(void);
int64_t u_copy_mb(void);
int64_t u_assemble(void);
int64_t u_imp_fail(int64_t u_message, int64_t u_ln);
int64_t u_imp_read(int64_t u_d, int64_t u_path);
int64_t u_imp_at(int64_t u_d, int64_t u_idx);
int64_t u_imp_remember(int64_t u_path);
int64_t u_imp_same(int64_t u_off, int64_t u_len, int64_t u_path);
int64_t u_imp_push_ex(int64_t u_c, int64_t u_ln);
int64_t u_imp_expand(int64_t u_path, int64_t u_depth, int64_t u_from_line);
int64_t u_imp_run(void);
int64_t u_src[1048576LL];
int64_t u_txt[2097152LL];
int64_t u_tkind[262144LL];
int64_t u_tval[262144LL];
int64_t u_toff[262144LL];
int64_t u_tlen[262144LL];
int64_t u_tline[262144LL];
int64_t u_tmin[262144LL];
int64_t u_line;
int64_t u_tcount;
int64_t u_tpos;
int64_t u_src_len;
int64_t u_text_len;
int64_t u_spos;
int64_t u_ex[1048576LL];
int64_t u_ex_len;
int64_t u_imp_depth;
int64_t u_imp_pb[131072LL];
int64_t u_imp_pb_len;
int64_t u_imp_st_off[16LL];
int64_t u_imp_st_len[16LL];
int64_t u_imp_hv_off[256LL];
int64_t u_imp_hv_len[256LL];
int64_t u_imp_hv_count;
int64_t u_imp_tmp[4096LL];
int64_t u_imp_s0[1048576LL];
int64_t u_imp_s1[1048576LL];
int64_t u_imp_s2[1048576LL];
int64_t u_imp_s3[1048576LL];
int64_t u_imp_s4[1048576LL];
int64_t u_imp_s5[1048576LL];
int64_t u_imp_s6[1048576LL];
int64_t u_imp_s7[1048576LL];
int64_t u_pre[1048576LL];
int64_t u_pre_len;
int64_t u_mb[1048576LL];
int64_t u_mb_len;
int64_t u_out[2097152LL];
int64_t u_out_len;
int64_t u_target;
int64_t u_uses_arg;
int64_t u_uses_baca;
int64_t u_uses_tulis;
int64_t u_fast_mode;
int64_t u_last_name;
int64_t u_last_expr_name;
int64_t u_last_plain_name;
int64_t u_param_count;
int64_t u_params[64LL];
int64_t u_scan_depth;
int64_t u_more;
int64_t u_cap[2097152LL];
int64_t u_cap_top;
int64_t u_cap_depth;
int64_t u_cap_base[256LL];
int64_t u_cap_len[256LL];
int64_t u_cap_last_base;
int64_t u_cap_last_len;
int64_t u_sink;
int64_t u_expr_depth;
int64_t u_op_base[32768LL];
int64_t u_op_len[32768LL];
int64_t u_op_code[32768LL];
int64_t u_op_call[32768LL];
int64_t u_seq_id;
int64_t u_arg_sp;
int64_t u_arg_base[8192LL];
int64_t u_arg_len[8192LL];
int64_t u_arg_ty[8192LL];
int64_t u_arg_name[8192LL];
int64_t u_arg_spos[8192LL];
int64_t u_arg_epos[8192LL];
int64_t u_scan_argc;
int64_t u_scan_any;
int64_t u_scan_s[64LL];
int64_t u_scan_e[64LL];
int64_t u_replay_active;
int64_t u_replay_base;
int64_t u_replay_count;
int64_t u_replay_id;
int64_t u_arr_idx[256LL];
int64_t u_arr_size[256LL];
int64_t u_arr_count;
int64_t u_pos;
int64_t u_start;
int64_t u_stage_count;
int64_t u_ops[512LL];
int64_t u_args[512LL];
int64_t u_failed;
int64_t u_status;
int64_t u_i;
int64_t u_sym_tok[8192LL];
int64_t u_sym_ty[8192LL];
int64_t u_sym_depth[8192LL];
int64_t u_sym_count;
int64_t u_scope_depth;
int64_t u_last_type;
int64_t u_cur_ret;
int64_t u_sig_ret;
int64_t u_sig_np;
int64_t u_sig_pt[16LL];
int64_t u_fn_tok[512LL];
int64_t u_fn_ret[512LL];
int64_t u_fn_np[512LL];
int64_t u_fn_pt[8192LL];
int64_t u_fn_count;
int64_t u_fn_ext[512LL];
int64_t u_sig_extern;
int64_t u_inc_tok[64LL];
int64_t u_inc_count;
int64_t u_st_name[64LL];
int64_t u_st_field_tok[2048LL];
int64_t u_st_field_ty[2048LL];
int64_t u_st_field_n[64LL];
int64_t u_st_pos[64LL];
int64_t u_st_count;
int64_t u_en_name[64LL];
int64_t u_en_var_tok[2048LL];
int64_t u_en_var_n[64LL];
int64_t u_en_pos[64LL];
int64_t u_en_count;
int64_t u_last_lvalue;
int64_t u_itgt[8192LL];
int64_t u_itgt_len;
int64_t u_rng_ok[8192LL];
int64_t u_rng_val[8192LL];
int64_t u_rng_last;
int64_t u_lp_slot[64LL];
int64_t u_lp_bound[64LL];
int64_t u_lp_start[64LL];
int64_t u_lp_limit[64LL];
int64_t u_lp_le[64LL];
int64_t u_lp_desc[64LL];
int64_t u_lp_on[64LL];
int64_t u_lp_count;
int64_t u_iv_ok;
int64_t u_iv_lo;
int64_t u_iv_hi;
int64_t u_gd_tok;
int64_t u_gd_lo;
int64_t u_gd_hi;
int64_t u_gd_any;
int64_t u_cc_ok;
int64_t u_cc_val;
int64_t u_cc_index_hit;
int64_t u_cc_index_val;
int64_t u_li_ok;
int64_t u_li_val;
int64_t u_emit_char(int64_t u_c) {
    (void)u_c;
if (((((u_out_len >= 2097152LL))))) {
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: generated program too large\n")))))), "tulis_galat"), stderr))))));
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
(void)(((((u_out[alir_idx((int64_t)(((((u_out_len))))), (int64_t)(sizeof(u_out)/sizeof(u_out[0])))])))) = ((((u_c)))));
(void)(((((u_out_len)))) = ((((alir_addsub(u_out_len, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_text(int64_t u_s) {
    (void)u_s;
int64_t u_n = 0;
int64_t u_len = 0;
int64_t u_c = 0;
(void)(((((u_n)))) = ((((0LL)))));
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
while (((((u_n < u_len))))) {
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_n)))))))))));
(void)(((((u_emit_char(((((u_c))))))))));
(void)(((((u_n)))) = ((((alir_addsub(u_n, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_int(int64_t u_value) {
    (void)u_value;
int64_t u_digits[32LL] = {0};
int64_t u_count = 0;
int64_t u_negative = 0;
(void)(((((u_negative)))) = ((((0LL)))));
if (((((u_value < 0LL))))) {
(void)(((((u_negative)))) = ((((1LL)))));
(void)(((((u_value)))) = ((((alir_addsub(0LL, (int64_t)1, u_value))))));
}
(void)(((((u_count)))) = ((((0LL)))));
if (((((u_value) == (0LL))))) {
(void)(((((u_emit_char(((((48LL))))))))));
}
while (((((u_value > 0LL))))) {
(void)(((((u_digits[alir_idx((int64_t)(((((u_count))))), (int64_t)(sizeof(u_digits)/sizeof(u_digits[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
if (((((u_negative) == (1LL))))) {
(void)(((((u_emit_char(((((45LL))))))))));
}
while (((((u_count > 0LL))))) {
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)1, 1LL))))));
(void)(((((u_emit_char(((((u_digits[alir_idx((int64_t)(((((u_count))))), (int64_t)(sizeof(u_digits)/sizeof(u_digits[0])))]))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_op(int64_t u_op) {
    (void)u_op;
if (((((u_op) == (0LL))))) {
(void)(((((u_emit_char(((((43LL))))))))));
} else if (((((u_op) == (1LL))))) {
(void)(((((u_emit_char(((((45LL))))))))));
} else if (((((u_op) == (2LL))))) {
(void)(((((u_emit_char(((((42LL))))))))));
} else {
(void)(((((u_emit_char(((((47LL))))))))));
}


return ((((0LL))));
    return 0;
}

int64_t u_skip_ws(void) {
int64_t u_c = 0;
while (((((u_pos < u_src_len))))) {
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
if (((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (10LL))) || (((u_c) == (13LL))))) {
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
} else {
return ((((0LL))));
}
}
return ((((0LL))));
    return 0;
}

int64_t u_match_word(int64_t u_word) {
    (void)u_word;
int64_t u_n = 0;
int64_t u_len = 0;
int64_t u_c = 0;
(void)(((((u_n)))) = ((((0LL)))));
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_word)))))))))));
while (((((u_n < u_len))))) {
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_word))))), (int64_t)(((((u_n)))))))))));
if (((((alir_addsub(u_pos, (int64_t)0, u_n) >= u_src_len))))) {
return ((((0LL))));
}
if (((((u_src[alir_idx((int64_t)(((((alir_addsub(u_pos, (int64_t)0, u_n)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (u_c))))) {
return ((((0LL))));
}
(void)(((((u_n)))) = ((((alir_addsub(u_n, (int64_t)0, 1LL))))));
}
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, u_n))))));
return ((((1LL))));
return ((((0LL))));
    return 0;
}

int64_t u_match_arrow(void) {
if (((((alir_addsub(u_pos, (int64_t)0, 1LL) >= u_src_len))))) {
return ((((0LL))));
}
if (((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (45LL))))) {
return ((((0LL))));
}
if (((((u_src[alir_idx((int64_t)(((((alir_addsub(u_pos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (62LL))))) {
return ((((0LL))));
}
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 2LL))))));
return ((((1LL))));
    return 0;
}

int64_t u_read_int(void) {
int64_t u_sign = 0;
int64_t u_value = 0;
int64_t u_c = 0;
int64_t u_digits = 0;
(void)(((((u_sign)))) = ((((1LL)))));
(void)(((((u_value)))) = ((((0LL)))));
(void)(((((u_digits)))) = ((((0LL)))));
(void)(((((u_failed)))) = ((((0LL)))));
if (((((u_pos < u_src_len))))) {
if (((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL))))) {
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
}
}
while (((((u_pos < u_src_len))))) {
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
if (((((u_c < 48LL))))) {
if (((((u_digits) == (0LL))))) {
(void)(((((u_failed)))) = ((((1LL)))));
}
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
}
if (((((u_c > 57LL))))) {
if (((((u_digits) == (0LL))))) {
(void)(((((u_failed)))) = ((((1LL)))));
}
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
}
if (((((u_value > alir_muldivmod((((((alir_addsub(9223372036854775807LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 48LL)))))))))))), (int64_t)1, 10LL)))))) {
(void)(((((u_failed)))) = ((((1LL)))));
return ((((0LL))));
}
(void)(((((u_value)))) = ((((alir_addsub(alir_muldivmod(u_value, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_c, (int64_t)1, 48LL))))))))))));
(void)(((((u_digits)))) = ((((alir_addsub(u_digits, (int64_t)0, 1LL))))));
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
}
if (((((u_digits) == (0LL))))) {
(void)(((((u_failed)))) = ((((1LL)))));
}
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
    return 0;
}

int64_t u_read_op(void) {
if (((((u_match_word(((((((int64_t)(intptr_t)"tambah"))))))))))) {
return ((((0LL))));
}
if (((((u_match_word(((((((int64_t)(intptr_t)"kurang"))))))))))) {
return ((((1LL))));
}
if (((((u_match_word(((((((int64_t)(intptr_t)"kali"))))))))))) {
return ((((2LL))));
}
if (((((u_match_word(((((((int64_t)(intptr_t)"bagi"))))))))))) {
return ((((3LL))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_parse_stages(void) {
int64_t u_op = 0;
int64_t u_argument = 0;
(void)(((((u_stage_count)))) = ((((0LL)))));
(void)(((((u_skip_ws())))));
(void)(((((u_start)))) = ((((u_read_int())))));
if (((((u_failed) == (1LL))))) {
return ((((1LL))));
}
while (((((1LL))))) {
(void)(((((u_skip_ws())))));
if (((({ int64_t alir_e0_0 = (int64_t)(intptr_t)((u_match_arrow())); int64_t alir_e0_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e0_r = (alir_e0_0  == alir_e0_1); alir_e0_r; })))) {
return ((((2LL))));
}
(void)(((((u_skip_ws())))));
if (((((u_match_word(((((((int64_t)(intptr_t)"cetak"))))))))))) {
(void)(((((u_skip_ws())))));
if (((((u_pos) != (u_src_len))))) {
return ((((3LL))));
}
return ((((0LL))));
}
(void)(((((u_op)))) = ((((u_read_op())))));
if (((((u_op < 0LL))))) {
return ((((4LL))));
}
(void)(((((u_skip_ws())))));
(void)(((((u_argument)))) = ((((u_read_int())))));
if (((((u_failed) == (1LL))))) {
return ((((5LL))));
}
if (((((u_stage_count >= 512LL))))) {
return ((((6LL))));
}
(void)(((((u_ops[alir_idx((int64_t)(((((u_stage_count))))), (int64_t)(sizeof(u_ops)/sizeof(u_ops[0])))])))) = ((((u_op)))));
(void)(((((u_args[alir_idx((int64_t)(((((u_stage_count))))), (int64_t)(sizeof(u_args)/sizeof(u_args[0])))])))) = ((((u_argument)))));
(void)(((((u_stage_count)))) = ((((alir_addsub(u_stage_count, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_compile_pipeline(void) {
(void)(((((u_pos)))) = ((((0LL)))));
(void)(((((u_out_len)))) = ((((0LL)))));
(void)(((((u_status)))) = ((((u_parse_stages())))));
if (((((u_status) != (0LL))))) {
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: invalid pipeline input\n")))))), "tulis_galat"), stderr))))));
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"#include <stdio.h>\n")))))))))));
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"int main(void) {\n")))))))))));
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"    printf(\"%lld\\n\", (long long)(")))))))))));
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_stage_count))))) {
(void)(((((u_emit_char(((((40LL))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_emit_int(((((u_start))))))))));
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_stage_count))))) {
(void)(((((u_emit_char(((((32LL))))))))));
(void)(((((u_emit_op(((((u_ops[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_ops)/sizeof(u_ops[0])))]))))))))));
(void)(((((u_emit_char(((((32LL))))))))));
(void)(((((u_emit_int(((((u_args[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_args)/sizeof(u_args[0])))]))))))))));
(void)(((((u_emit_char(((((41LL))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"));\n    return 0;\n}\n")))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_is_pipeline(void) {
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && (((((((u_src[((((u_k))))]) == (32LL))) || (((u_src[((((u_k))))]) == (9LL))) || (((u_src[((((u_k))))]) == (10LL))) || (((u_src[((((u_k))))]) == (13LL)))))))))) {
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((u_k < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL))))) {
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((u_k >= u_src_len))) || ((((!u_is_digit(((((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))))))))) {
return ((((0LL))));
}
while (((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && ((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))))) {
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
while (((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && (((((((u_src[((((u_k))))]) == (32LL))) || (((u_src[((((u_k))))]) == (9LL))) || (((u_src[((((u_k))))]) == (10LL))) || (((u_src[((((u_k))))]) == (13LL)))))))))) {
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((alir_addsub(u_k, (int64_t)0, 1LL) < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL)) && ((u_src[alir_idx((int64_t)(((((alir_addsub(u_k, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (62LL))))) {
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_fail(int64_t u_message) {
    (void)u_message;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: line ")))))), "tulis_galat"), stderr))))));
(void)(((((fprintf(stderr, "%lld", (long long)(((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))))))))));
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)": ")))))), "tulis_galat"), stderr))))));
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((u_message))))), "tulis_galat"), stderr))))));
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_is_letter(int64_t u_c) {
    (void)u_c;
if (((((u_c >= 97LL)) && ((u_c <= 122LL))))) {
return ((((1))));
}
if (((((u_c >= 65LL)) && ((u_c <= 90LL))))) {
return ((((1))));
}
if (((((u_c) == (95LL))))) {
return ((((1))));
}
return ((((0))));
    return 0;
}

int64_t u_is_digit(int64_t u_c) {
    (void)u_c;
if (((((u_c >= 48LL)) && ((u_c <= 57LL))))) {
return ((((1))));
}
return ((((0))));
    return 0;
}

int64_t u_push_tok(int64_t u_kind, int64_t u_value, int64_t u_off, int64_t u_length) {
    (void)u_kind;
    (void)u_value;
    (void)u_off;
    (void)u_length;
if (((((u_tcount >= 262144LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"input has too many tokens\n")))))))))));
}
(void)(((((u_tkind[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))) = ((((u_kind)))));
(void)(((((u_tval[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))) = ((((u_value)))));
(void)(((((u_toff[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))])))) = ((((u_off)))));
(void)(((((u_tlen[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))) = ((((u_length)))));
(void)(((((u_tline[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))) = ((((u_line)))));
(void)(((((u_tmin[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))])))) = ((((0LL)))));
(void)(((((u_tcount)))) = ((((alir_addsub(u_tcount, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_text_eq(int64_t u_off, int64_t u_length, int64_t u_literal) {
    (void)u_off;
    (void)u_length;
    (void)u_literal;
int64_t u_k = 0;
int64_t u_c = 0;
(void)(((((u_k)))) = ((((0LL)))));
if (((({ int64_t alir_e1_0 = (int64_t)(intptr_t)((u_length)); int64_t alir_e1_1 = (int64_t)(intptr_t)((alir_teks_panjang((const char *)(intptr_t)(((((u_literal)))))))); int64_t alir_e1_r = (alir_e1_0  != alir_e1_1); alir_e1_r; })))) {
return ((((0LL))));
}
while (((((u_k < u_length))))) {
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_literal))))), (int64_t)(((((u_k)))))))))));
if (((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_c))))) {
return ((((0LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((1LL))));
    return 0;
}

int64_t u_kw_kind(int64_t u_off, int64_t u_length) {
    (void)u_off;
    (void)u_length;
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"fungsi"))))))))))) {
return ((((29LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"state"))))))))))) {
return ((((30LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"int"))))))))))) {
return ((((31LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"jika"))))))))))) {
return ((((32LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"selain"))))))))))) {
return ((((33LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"selama"))))))))))) {
return ((((34LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"kembali"))))))))))) {
return ((((35LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"teks"))))))))))) {
return ((((36LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"bool"))))))))))) {
return ((((37LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"benar"))))))))))) {
return ((((38LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"salah"))))))))))) {
return ((((39LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"struktur"))))))))))) {
return ((((40LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"enum"))))))))))) {
return ((((42LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"sertakan"))))))))))) {
return ((((43LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"ekstern"))))))))))) {
return ((((44LL))));
}
if (((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"ptr"))))))))))) {
return ((((45LL))));
}
return ((((3LL))));
    return 0;
}

int64_t u_lex_string(void) {
int64_t u_c = 0;
int64_t u_off = 0;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_off)))) = ((((u_text_len)))));
while (((((1LL))))) {
if (((((u_spos >= u_src_len))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"unterminated string\n")))))))))));
}
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
if (((((u_c) == (34LL))))) {
(void)(((((u_push_tok(((((2LL)))), ((((0LL)))), ((((u_off)))), ((((alir_addsub(u_text_len, (int64_t)1, u_off)))))))))));
return ((((0LL))));
}
if (((((u_c) == (10LL))) || (((u_c) == (13LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"newline inside string\n")))))))))));
}
if (((((u_c) == (92LL))))) {
if (((((u_spos >= u_src_len))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"unterminated string\n")))))))))));
}
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
if (((((u_c) == (110LL))))) {
(void)(((((u_c)))) = ((((10LL)))));
} else if (((((u_c) == (114LL))))) {
(void)(((((u_c)))) = ((((13LL)))));
} else if (((((u_c) == (116LL))))) {
(void)(((((u_c)))) = ((((9LL)))));
} else if (((((u_c) == (92LL))))) {
(void)(((((u_c)))) = ((((92LL)))));
} else if (((((u_c) == (34LL))))) {
(void)(((((u_c)))) = ((((34LL)))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"bad string escape\n")))))))))));
}




}
if ((((((((((u_c < 32LL)) && ((u_c) != (10LL)) && ((u_c) != (13LL)) && ((u_c) != (9LL)))))))) || (((u_c > 126LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"string must use printable ASCII\n")))))))))));
}
if (((((u_text_len >= 2097152LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"text buffer full\n")))))))))));
}
(void)(((((u_txt[alir_idx((int64_t)(((((u_text_len))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))) = ((((u_c)))));
(void)(((((u_text_len)))) = ((((alir_addsub(u_text_len, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_lex_all(void) {
int64_t u_c = 0;
int64_t u_off = 0;
int64_t u_val = 0;
int64_t u_k = 0;
int64_t u_len = 0;
int64_t u_exact = 0;
(void)(((((u_tcount)))) = ((((0LL)))));
(void)(((((u_tpos)))) = ((((0LL)))));
(void)(((((u_text_len)))) = ((((0LL)))));
(void)(((((u_spos)))) = ((((0LL)))));
(void)(((((u_line)))) = ((((1LL)))));
while (((((u_spos < u_src_len))))) {
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
if (((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (13LL))) || (((u_c) == (10LL))))) {
if (((((u_c) == (10LL))))) {
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
} else if (((((u_c) == (35LL))))) {
while (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (10LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
} else if (((((u_is_digit(((((u_c)))))))))) {
(void)(((((u_off)))) = ((((u_spos)))));
while (((((u_spos < u_src_len)) && ((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
(void)(((((u_len)))) = ((((alir_addsub(u_spos, (int64_t)1, u_off))))));
if (((((u_len) == (19LL))))) {
(void)(((((u_exact)))) = ((((1LL)))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < 19LL))))) {
if (((({ int64_t alir_e2_0 = (int64_t)(intptr_t)((u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])); int64_t alir_e2_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775808")))))), (int64_t)(((((u_k)))))))); int64_t alir_e2_r = (alir_e2_0  != alir_e2_1); alir_e2_r; })))) {
(void)(((((u_exact)))) = ((((0LL)))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((u_exact) == (1LL))))) {
(void)(((((u_push_tok(((((1LL)))), ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))), ((((0LL)))), ((((0LL))))))))));
(void)(((((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_tcount, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))])))) = ((((1LL)))));
} else {
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < 19LL))))) {
if ((((({ int64_t alir_c3_0 = (u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]); int64_t alir_c3_1 = (alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775807")))))), (int64_t)(((((u_k))))))); (alir_c3_0  > alir_c3_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
} else if ((((({ int64_t alir_c4_0 = (u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]); int64_t alir_c4_1 = (alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775807")))))), (int64_t)(((((u_k))))))); (alir_c4_0  < alir_c4_1); }))))) {
(void)(((((u_k)))) = ((((19LL)))));
} else {
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}

}
(void)(((((u_val)))) = ((((0LL)))));
(void)(((((u_k)))) = ((((u_off)))));
while (((((u_k < alir_addsub(u_off, (int64_t)0, u_len)))))) {
(void)(((((u_val)))) = ((((alir_addsub(alir_muldivmod(u_val, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))], (int64_t)1, 48LL))))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_push_tok(((((1LL)))), ((((u_val)))), ((((0LL)))), ((((0LL))))))))));
}
} else {
if (((((u_len > 19LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
}
(void)(((((u_val)))) = ((((0LL)))));
(void)(((((u_k)))) = ((((u_off)))));
while (((((u_k < alir_addsub(u_off, (int64_t)0, u_len)))))) {
(void)(((((u_val)))) = ((((alir_addsub(alir_muldivmod(u_val, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))], (int64_t)1, 48LL))))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_push_tok(((((1LL)))), ((((u_val)))), ((((0LL)))), ((((0LL))))))))));
}
} else if (((((u_is_letter(((((u_c)))))))))) {
(void)(((((u_off)))) = ((((u_text_len)))));
while (((((u_spos < u_src_len)) && (((((((u_is_letter(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))) || (((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))))))))))))) {
if (((((u_text_len >= 2097152LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"text buffer full\n")))))))))));
}
(void)(((((u_txt[alir_idx((int64_t)(((((u_text_len))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
(void)(((((u_text_len)))) = ((((alir_addsub(u_text_len, (int64_t)0, 1LL))))));
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
(void)(((((({ int64_t alir_q5_0 = ((((u_kw_kind(((((u_off)))), ((((alir_addsub(u_text_len, (int64_t)1, u_off)))))))))); int64_t alir_q5_1 = ((((0LL)))); int64_t alir_q5_2 = ((((u_off)))); int64_t alir_q5_3 = ((((alir_addsub(u_text_len, (int64_t)1, u_off))))); u_push_tok(alir_q5_0, alir_q5_1, alir_q5_2, alir_q5_3); }))))));
} else if (((((u_c) == (34LL))))) {
(void)(((((u_lex_string())))));
} else {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
if (((((u_c) == (43LL))))) {
(void)(((((u_push_tok(((((4LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (45LL))))) {
if (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (62LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_push_tok(((((28LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
(void)(((((u_push_tok(((((5LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if (((((u_c) == (42LL))))) {
(void)(((((u_push_tok(((((6LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (47LL))))) {
(void)(((((u_push_tok(((((7LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (37LL))))) {
(void)(((((u_push_tok(((((8LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (40LL))))) {
(void)(((((u_push_tok(((((18LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (41LL))))) {
(void)(((((u_push_tok(((((19LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (123LL))))) {
(void)(((((u_push_tok(((((20LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (125LL))))) {
(void)(((((u_push_tok(((((21LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (91LL))))) {
(void)(((((u_push_tok(((((22LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (93LL))))) {
(void)(((((u_push_tok(((((23LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (44LL))))) {
(void)(((((u_push_tok(((((24LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (59LL))))) {
(void)(((((u_push_tok(((((25LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (58LL))))) {
(void)(((((u_push_tok(((((26LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (46LL))))) {
(void)(((((u_push_tok(((((41LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if (((((u_c) == (61LL))))) {
if (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_push_tok(((((13LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
(void)(((((u_push_tok(((((27LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if (((((u_c) == (33LL))))) {
if (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_push_tok(((((14LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
(void)(((((u_push_tok(((((17LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if (((((u_c) == (60LL))))) {
if (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_push_tok(((((11LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
(void)(((((u_push_tok(((((9LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if (((((u_c) == (62LL))))) {
if (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_push_tok(((((12LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
(void)(((((u_push_tok(((((10LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if (((((u_c) == (38LL))))) {
if (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (38LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_push_tok(((((15LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected &&\n")))))))))));
}
} else if (((((u_c) == (124LL))))) {
if (((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (124LL))))) {
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
(void)(((((u_push_tok(((((16LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected ||\n")))))))))));
}
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"unexpected character\n")))))))))));
}




















}




}
(void)(((((u_push_tok(((((0LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_outc(int64_t u_c) {
    (void)u_c;
int64_t u_idx = 0;
if (((((u_sink) != (0LL))))) {
return ((((0LL))));
}
if (((((u_cap_depth > 0LL))))) {
(void)(((((u_idx)))) = ((((alir_addsub(u_cap_base[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))], (int64_t)0, u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))]))))));
if (((((u_idx >= alir_addsub(u_cap_base[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))], (int64_t)0, 8192LL)))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too large\n")))))))))));
}
(void)(((((u_cap[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_cap)/sizeof(u_cap[0])))])))) = ((((u_c)))));
(void)(((((u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))])))) = ((((alir_addsub(u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))], (int64_t)0, 1LL))))));
} else if (((((u_target) == (0LL))))) {
if (((((u_pre_len >= 1048576LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
(void)(((((u_pre[alir_idx((int64_t)(((((u_pre_len))))), (int64_t)(sizeof(u_pre)/sizeof(u_pre[0])))])))) = ((((u_c)))));
(void)(((((u_pre_len)))) = ((((alir_addsub(u_pre_len, (int64_t)0, 1LL))))));
} else {
if (((((u_mb_len >= 1048576LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
(void)(((((u_mb[alir_idx((int64_t)(((((u_mb_len))))), (int64_t)(sizeof(u_mb)/sizeof(u_mb[0])))])))) = ((((u_c)))));
(void)(((((u_mb_len)))) = ((((alir_addsub(u_mb_len, (int64_t)0, 1LL))))));
}

return ((((0LL))));
    return 0;
}

int64_t u_cap_push(void) {
if (((((u_cap_depth >= 256LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
(void)(((((u_cap_base[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))])))) = ((((u_cap_top)))));
(void)(((((u_cap_len[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))])))) = ((((0LL)))));
(void)(((((u_cap_top)))) = ((((alir_addsub(u_cap_top, (int64_t)0, 8192LL))))));
if (((((u_cap_top > 2097152LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too large\n")))))))))));
}
(void)(((((u_cap_depth)))) = ((((alir_addsub(u_cap_depth, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_cap_pop(void) {
(void)(((((u_cap_depth)))) = ((((alir_addsub(u_cap_depth, (int64_t)1, 1LL))))));
(void)(((((u_cap_last_base)))) = ((((u_cap_base[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))])))));
(void)(((((u_cap_last_len)))) = ((((u_cap_len[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))])))));
return ((((0LL))));
    return 0;
}

int64_t u_cap_emit(int64_t u_base, int64_t u_length) {
    (void)u_base;
    (void)u_length;
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_length))))) {
(void)(((((u_outc(((((u_cap[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_cap)/sizeof(u_cap[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_oadd(int64_t u_c) {
    (void)u_c;
if (((((u_out_len >= 2097152LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
(void)(((((u_out[alir_idx((int64_t)(((((u_out_len))))), (int64_t)(sizeof(u_out)/sizeof(u_out[0])))])))) = ((((u_c)))));
(void)(((((u_out_len)))) = ((((alir_addsub(u_out_len, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_outs(int64_t u_s) {
    (void)u_s;
int64_t u_k = 0;
int64_t u_len = 0;
int64_t u_c = 0;
(void)(((((u_k)))) = ((((0LL)))));
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
while (((((u_k < u_len))))) {
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
(void)(((((u_outc(((((u_c))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_oadds(int64_t u_s) {
    (void)u_s;
int64_t u_k = 0;
int64_t u_len = 0;
int64_t u_c = 0;
(void)(((((u_k)))) = ((((0LL)))));
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
while (((((u_k < u_len))))) {
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
(void)(((((u_oadd(((((u_c))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_outn(int64_t u_value) {
    (void)u_value;
int64_t u_d[32LL] = {0};
int64_t u_cnt = 0;
int64_t u_neg = 0;
if (((((u_value) == (alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL)))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"(-9223372036854775807LL - 1LL)")))))))))));
return ((((0LL))));
}
(void)(((((u_neg)))) = ((((0LL)))));
if (((((u_value < 0LL))))) {
(void)(((((u_neg)))) = ((((1LL)))));
(void)(((((u_value)))) = ((((alir_addsub(0LL, (int64_t)1, u_value))))));
}
(void)(((((u_cnt)))) = ((((0LL)))));
if (((((u_value) == (0LL))))) {
(void)(((((u_d[0])))) = ((((48LL)))));
(void)(((((u_cnt)))) = ((((1LL)))));
}
while (((((u_value > 0LL))))) {
(void)(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
if (((((u_neg) == (1LL))))) {
(void)(((((u_outc(((((45LL))))))))));
}
while (((((u_cnt > 0LL))))) {
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
(void)(((((u_outc(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"LL")))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_outnum(int64_t u_value) {
    (void)u_value;
int64_t u_d[32LL] = {0};
int64_t u_cnt = 0;
(void)(((((u_cnt)))) = ((((0LL)))));
if (((((u_value) == (0LL))))) {
(void)(((((u_outc(((((48LL))))))))));
return ((((0LL))));
}
while (((((u_value > 0LL))))) {
(void)(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
while (((((u_cnt > 0LL))))) {
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
(void)(((((u_outc(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_span_has_call(int64_t u_start, int64_t u_end) {
    (void)u_start;
    (void)u_end;
int64_t u_k = 0;
(void)(((((u_k)))) = ((((u_start)))));
while (((((alir_addsub(u_k, (int64_t)0, 1LL) < u_end))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_k, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
return ((((1LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_expr_has_call_here(void) {
int64_t u_p = 0;
int64_t u_depth = 0;
int64_t u_done = 0;
int64_t u_k = 0;
(void)(((((u_p)))) = ((((u_tpos)))));
(void)(((((u_depth)))) = ((((0LL)))));
(void)(((((u_done)))) = ((((0LL)))));
while (((((u_done) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL))))) {
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_k) == (18LL))) || (((u_k) == (22LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if (((((u_k) == (19LL))) || (((u_k) == (23LL))))) {
if (((((u_depth > 0LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
} else {
(void)(((((u_done)))) = ((((1LL)))));
}
} else if (((((u_depth) == (0LL)) && (((((((u_k) == (15LL))) || (((u_k) == (16LL))) || (((u_k) == (20LL))) || (((u_k) == (21LL))) || (((u_k) == (24LL))) || (((u_k) == (25LL))) || (((u_k) == (26LL))) || (((u_k) == (27LL))) || (((u_k) == (28LL))) || ((((((((u_k >= 29LL)) && ((u_k) != (38LL)) && ((u_k) != (39LL)) && ((u_k) != (41LL))))))))))))))) {
(void)(((((u_done)))) = ((((1LL)))));
}


if (((((u_done) == (0LL)) && ((u_k) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
return ((((1LL))));
}
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_seq_var(int64_t u_id, int64_t u_idx) {
    (void)u_id;
    (void)u_idx;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_s")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
(void)(((((u_outnum(((((u_idx))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_arith_seq(int64_t u_level, int64_t u_count, int64_t u_mul) {
    (void)u_level;
    (void)u_count;
    (void)u_mul;
int64_t u_k = 0;
int64_t u_id = 0;
int64_t u_op = 0;
(void)(((((u_id)))) = ((((u_seq_id)))));
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t ")))))))))));
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (")))))))))));
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_count))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t ")))))))))));
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (")))))))))));
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
if (((((u_k) == (0LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_r")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
}
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
if (((((u_fast_mode) == (0LL))))) {
if (((((u_mul) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_muldivmod(")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_addsub(")))))))))));
}
if (((((u_k) == (0LL))))) {
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
(void)(((((u_outnum(((((u_op))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
} else {
if (((((u_k) == (0LL))))) {
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
}
if (((((u_mul) == (1LL))))) {
if (((((u_op) == (0LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" * ")))))))))));
} else if (((((u_op) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" / ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" % ")))))))))));
}

} else {
if (((((u_op) == (0LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" + ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" - ")))))))))));
}
}
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"; ")))))))))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_outtok(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
(void)(((((u_outc(((((117LL))))))))));
(void)(((((u_outc(((((95LL))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
(void)(((((u_outc(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_outraw(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
(void)(((((u_outc(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_string_at(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
int64_t u_c = 0;
(void)(((((u_outs(((((((int64_t)(intptr_t)"((int64_t)(intptr_t)\"")))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
(void)(((((u_c)))) = ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))));
if (((((u_c) == (34LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\\"")))))))))));
} else if (((((u_c) == (92LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\\\")))))))))));
} else if (((((u_c) == (10LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\n")))))))))));
} else if (((((u_c) == (13LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\r")))))))))));
} else if (((((u_c) == (9LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\t")))))))))));
} else {
(void)(((((u_outc(((((u_c))))))))));
}




(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"\")")))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_is_name(int64_t u_idx, int64_t u_literal) {
    (void)u_idx;
    (void)u_literal;
int64_t u_k = 0;
int64_t u_c = 0;
(void)(((((u_k)))) = ((((0LL)))));
if (((({ int64_t alir_e6_0 = (int64_t)(intptr_t)((alir_teks_panjang((const char *)(intptr_t)(((((u_literal)))))))); int64_t alir_e6_1 = (int64_t)(intptr_t)((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])); int64_t alir_e6_r = (alir_e6_0  != alir_e6_1); alir_e6_r; })))) {
return ((((0LL))));
}
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_literal))))), (int64_t)(((((u_k)))))))))));
if (((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_c))))) {
return ((((0LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((1LL))));
    return 0;
}

int64_t u_token_text_equal(int64_t u_a, int64_t u_b) {
    (void)u_a;
    (void)u_b;
int64_t u_k = 0;
if (((((u_tlen[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]) != (u_tlen[alir_idx((int64_t)(((((u_b))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
return ((((0LL))));
}
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
if (((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_b))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))) {
return ((((0LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((1LL))));
    return 0;
}

int64_t u_array_size_of(int64_t u_name_idx) {
    (void)u_name_idx;
int64_t u_k = 0;
int64_t u_found = 0;
int64_t u_size = 0;
(void)(((((u_found)))) = ((((0LL)))));
(void)(((((u_size)))) = ((((0LL)))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_arr_count))))) {
if (((((u_token_text_equal(((((u_arr_idx[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))])))), ((((u_name_idx)))))))))) {
if (((((u_found) == (0LL))))) {
(void)(((((u_found)))) = ((((1LL)))));
(void)(((((u_size)))) = ((((u_arr_size[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))])))));
} else if (((((u_arr_size[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))]) != (u_size))))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}

}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((u_found) == (0LL))))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
return ((((u_size))));
    return 0;
}

int64_t u_struct_slot(int64_t u_name_idx) {
    (void)u_name_idx;
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_st_count))))) {
if (((((u_token_text_equal(((((u_st_name[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))])))), ((((u_name_idx)))))))))) {
return ((((u_k))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_struct_field_slot(int64_t u_sid, int64_t u_field_idx) {
    (void)u_sid;
    (void)u_field_idx;
int64_t u_k = 0;
int64_t u_base = 0;
(void)(((((u_base)))) = ((((alir_muldivmod(u_sid, (int64_t)0, 32LL))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_st_field_n[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]))))) {
if (((((u_token_text_equal(((((u_st_field_tok[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))])))), ((((u_field_idx)))))))))) {
return ((((alir_addsub(u_base, (int64_t)0, u_k)))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_enum_slot(int64_t u_name_idx) {
    (void)u_name_idx;
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_en_count))))) {
if (((((u_token_text_equal(((((u_en_name[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_en_name)/sizeof(u_en_name[0])))])))), ((((u_name_idx)))))))))) {
return ((((u_k))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_enum_variant_slot(int64_t u_eid, int64_t u_tok_idx) {
    (void)u_eid;
    (void)u_tok_idx;
int64_t u_k = 0;
int64_t u_base = 0;
(void)(((((u_base)))) = ((((alir_muldivmod(u_eid, (int64_t)0, 32LL))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_en_var_n[alir_idx((int64_t)(((((u_eid))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))]))))) {
if (((((u_token_text_equal(((((u_en_var_tok[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_en_var_tok)/sizeof(u_en_var_tok[0])))])))), ((((u_tok_idx)))))))))) {
return ((((alir_addsub(u_base, (int64_t)0, u_k)))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_variant_enum(int64_t u_tok_idx) {
    (void)u_tok_idx;
int64_t u_e = 0;
(void)(((((u_e)))) = ((((0LL)))));
while (((((u_e < u_en_count))))) {
if ((((({ int64_t alir_c7_0 = (u_enum_variant_slot(((((u_e)))), ((((u_tok_idx)))))); int64_t alir_c7_1 = (0LL); (alir_c7_0  >= alir_c7_1); }))))) {
return ((((u_e))));
}
(void)(((((u_e)))) = ((((alir_addsub(u_e, (int64_t)0, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_is_array_type(int64_t u_ty) {
    (void)u_ty;
if (((((u_ty) == (3LL))) || ((((((((u_ty >= 300LL)) && ((u_ty < 400LL)))))))))) {
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_array_element_type(int64_t u_ty) {
    (void)u_ty;
if (((((u_ty) == (3LL))))) {
return ((((1LL))));
}
return (((((((((alir_addsub(u_ty, (int64_t)1, 200LL))))))))));
    return 0;
}

int64_t u_emit_c_type(int64_t u_ty) {
    (void)u_ty;
if (((((u_ty >= 100LL)) && ((u_ty < 200LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_st_")))))))))));
(void)(((((u_outraw(((((u_st_name[alir_idx((int64_t)(((((alir_addsub(u_ty, (int64_t)1, 100LL)))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))]))))))))));
} else if (((((u_ty >= 300LL)) && ((u_ty < 400LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_st_")))))))))));
(void)(((((u_outraw(((((u_st_name[alir_idx((int64_t)(((((alir_addsub(u_ty, (int64_t)1, 300LL)))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))]))))))))));
} else if (((((u_ty) == (5LL))) || (((u_ty) == (6LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"void *")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t")))))))))));
}


return ((((0LL))));
    return 0;
}

int64_t u_parse_type(void) {
int64_t u_sid = 0;
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (31LL))))) {
(void)(((((u_advance())))));
return ((((1LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (45LL))))) {
(void)(((((u_advance())))));
return ((((5LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (36LL))))) {
(void)(((((u_advance())))));
return ((((2LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (37LL))))) {
(void)(((((u_advance())))));
return ((((4LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ({ int64_t alir_e8_0 = (int64_t)(intptr_t)((u_is_name(((((u_tpos)))), ((((((int64_t)(intptr_t)"daftar_int")))))))); int64_t alir_e8_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e8_r = (alir_e8_0  == alir_e8_1); alir_e8_r; })))) {
(void)(((((u_advance())))));
return ((((6LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL))))) {
(void)(((((u_sid)))) = ((((u_struct_slot(((((u_tpos))))))))));
if (((((u_sid >= 0LL))))) {
if (((((u_st_pos[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_pos)/sizeof(u_st_pos[0])))] >= u_tpos))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct used before its declaration\n")))))))))));
}
(void)(((((u_advance())))));
return ((((alir_addsub(100LL, (int64_t)0, u_sid)))));
}
(void)(((((u_sid)))) = ((((u_enum_slot(((((u_tpos))))))))));
if (((((u_sid >= 0LL))))) {
if (((((u_en_pos[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_en_pos)/sizeof(u_en_pos[0])))] >= u_tpos))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"enum used before its declaration\n")))))))))));
}
(void)(((((u_advance())))));
return ((((alir_addsub(200LL, (int64_t)0, u_sid)))));
}
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown type\n")))))))))));
}
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected type int, teks, bool, struktur, or enum\n")))))))))));
return ((((1LL))));
    return 0;
}

int64_t u_lookup_sym(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
if (((((u_scope_depth) == (0LL)) && (({ int64_t alir_c9_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c9_1 = (0LL); (alir_c9_0  >= alir_c9_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
while (((((u_k >= 0LL))))) {
if (((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx)))))))))) {
return ((((u_sym_ty[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_ty)/sizeof(u_sym_ty[0])))]))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_is_builtin_name(int64_t u_idx) {
    (void)u_idx;
if (((({ int64_t alir_e10_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak")))))))); int64_t alir_e10_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e10_r = (alir_e10_0  == alir_e10_1); alir_e10_r; })) || (({ int64_t alir_e11_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak_teks")))))))); int64_t alir_e11_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e11_r = (alir_e11_0  == alir_e11_1); alir_e11_r; })) || (({ int64_t alir_e12_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_teks")))))))); int64_t alir_e12_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e12_r = (alir_e12_0  == alir_e12_1); alir_e12_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e13_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat")))))))); int64_t alir_e13_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e13_r = (alir_e13_0  == alir_e13_1); alir_e13_r; })) || (({ int64_t alir_e14_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat_int")))))))); int64_t alir_e14_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e14_r = (alir_e14_0  == alir_e14_1); alir_e14_r; })) || (({ int64_t alir_e15_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_byte")))))))); int64_t alir_e15_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e15_r = (alir_e15_0  == alir_e15_1); alir_e15_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e16_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_arr")))))))); int64_t alir_e16_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e16_r = (alir_e16_0  == alir_e16_1); alir_e16_r; })) || (({ int64_t alir_e17_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"panjang")))))))); int64_t alir_e17_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e17_r = (alir_e17_0  == alir_e17_1); alir_e17_r; })) || (({ int64_t alir_e18_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"byte_teks")))))))); int64_t alir_e18_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e18_r = (alir_e18_0  == alir_e18_1); alir_e18_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e19_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_eq")))))))); int64_t alir_e19_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e19_r = (alir_e19_0  == alir_e19_1); alir_e19_r; })) || (({ int64_t alir_e20_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"baca_file")))))))); int64_t alir_e20_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e20_r = (alir_e20_0  == alir_e20_1); alir_e20_r; })) || (({ int64_t alir_e21_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"arg")))))))); int64_t alir_e21_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e21_r = (alir_e21_0  == alir_e21_1); alir_e21_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e22_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"argc")))))))); int64_t alir_e22_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e22_r = (alir_e22_0  == alir_e22_1); alir_e22_r; })) || (({ int64_t alir_e23_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"keluar")))))))); int64_t alir_e23_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e23_r = (alir_e23_0  == alir_e23_1); alir_e23_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e24_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alokasi_teks")))))))); int64_t alir_e24_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e24_r = (alir_e24_0  == alir_e24_1); alir_e24_r; })) || (({ int64_t alir_e25_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_salin")))))))); int64_t alir_e25_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e25_r = (alir_e25_0  == alir_e25_1); alir_e25_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e26_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_gabung")))))))); int64_t alir_e26_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e26_r = (alir_e26_0  == alir_e26_1); alir_e26_r; })) || (({ int64_t alir_e27_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas_teks")))))))); int64_t alir_e27_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e27_r = (alir_e27_0  == alir_e27_1); alir_e27_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e28_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_dari_arr")))))))); int64_t alir_e28_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e28_r = (alir_e28_0  == alir_e28_1); alir_e28_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e29_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alok")))))))); int64_t alir_e29_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e29_r = (alir_e29_0  == alir_e29_1); alir_e29_r; })) || (({ int64_t alir_e30_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas")))))))); int64_t alir_e30_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e30_r = (alir_e30_0  == alir_e30_1); alir_e30_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e31_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_set")))))))); int64_t alir_e31_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e31_r = (alir_e31_0  == alir_e31_1); alir_e31_r; })) || (({ int64_t alir_e32_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_byte")))))))); int64_t alir_e32_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e32_r = (alir_e32_0  == alir_e32_1); alir_e32_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e33_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_baru")))))))); int64_t alir_e33_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e33_r = (alir_e33_0  == alir_e33_1); alir_e33_r; })) || (({ int64_t alir_e34_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_dorong")))))))); int64_t alir_e34_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e34_r = (alir_e34_0  == alir_e34_1); alir_e34_r; })) || (({ int64_t alir_e35_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ambil")))))))); int64_t alir_e35_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e35_r = (alir_e35_0  == alir_e35_1); alir_e35_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e36_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ubah")))))))); int64_t alir_e36_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e36_r = (alir_e36_0  == alir_e36_1); alir_e36_r; })) || (({ int64_t alir_e37_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_panjang")))))))); int64_t alir_e37_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e37_r = (alir_e37_0  == alir_e37_1); alir_e37_r; })) || (({ int64_t alir_e38_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_bebas")))))))); int64_t alir_e38_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e38_r = (alir_e38_0  == alir_e38_1); alir_e38_r; })))) {
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_is_c_reserved_name(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
if (((((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))] >= 5LL))))) {
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < 5LL)) && ({ int64_t alir_e39_0 = (int64_t)(intptr_t)((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])); int64_t alir_e39_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"alir_")))))), (int64_t)(((((u_k)))))))); int64_t alir_e39_r = (alir_e39_0  == alir_e39_1); alir_e39_r; })))) {
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((u_k) == (5LL))))) {
return ((((1LL))));
}
}
if (((({ int64_t alir_e40_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"auto")))))))); int64_t alir_e40_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e40_r = (alir_e40_0  == alir_e40_1); alir_e40_r; })) || (({ int64_t alir_e41_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"break")))))))); int64_t alir_e41_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e41_r = (alir_e41_0  == alir_e41_1); alir_e41_r; })) || (({ int64_t alir_e42_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"case")))))))); int64_t alir_e42_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e42_r = (alir_e42_0  == alir_e42_1); alir_e42_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e43_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"char")))))))); int64_t alir_e43_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e43_r = (alir_e43_0  == alir_e43_1); alir_e43_r; })) || (({ int64_t alir_e44_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"const")))))))); int64_t alir_e44_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e44_r = (alir_e44_0  == alir_e44_1); alir_e44_r; })) || (({ int64_t alir_e45_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"continue")))))))); int64_t alir_e45_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e45_r = (alir_e45_0  == alir_e45_1); alir_e45_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e46_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"default")))))))); int64_t alir_e46_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e46_r = (alir_e46_0  == alir_e46_1); alir_e46_r; })) || (({ int64_t alir_e47_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"do")))))))); int64_t alir_e47_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e47_r = (alir_e47_0  == alir_e47_1); alir_e47_r; })) || (({ int64_t alir_e48_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"double")))))))); int64_t alir_e48_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e48_r = (alir_e48_0  == alir_e48_1); alir_e48_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e49_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"else")))))))); int64_t alir_e49_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e49_r = (alir_e49_0  == alir_e49_1); alir_e49_r; })) || (({ int64_t alir_e50_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"enum")))))))); int64_t alir_e50_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e50_r = (alir_e50_0  == alir_e50_1); alir_e50_r; })) || (({ int64_t alir_e51_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"extern")))))))); int64_t alir_e51_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e51_r = (alir_e51_0  == alir_e51_1); alir_e51_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e52_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"float")))))))); int64_t alir_e52_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e52_r = (alir_e52_0  == alir_e52_1); alir_e52_r; })) || (({ int64_t alir_e53_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"for")))))))); int64_t alir_e53_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e53_r = (alir_e53_0  == alir_e53_1); alir_e53_r; })) || (({ int64_t alir_e54_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"goto")))))))); int64_t alir_e54_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e54_r = (alir_e54_0  == alir_e54_1); alir_e54_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e55_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"if")))))))); int64_t alir_e55_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e55_r = (alir_e55_0  == alir_e55_1); alir_e55_r; })) || (({ int64_t alir_e56_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"inline")))))))); int64_t alir_e56_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e56_r = (alir_e56_0  == alir_e56_1); alir_e56_r; })) || (({ int64_t alir_e57_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"int")))))))); int64_t alir_e57_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e57_r = (alir_e57_0  == alir_e57_1); alir_e57_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e58_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"long")))))))); int64_t alir_e58_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e58_r = (alir_e58_0  == alir_e58_1); alir_e58_r; })) || (({ int64_t alir_e59_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"register")))))))); int64_t alir_e59_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e59_r = (alir_e59_0  == alir_e59_1); alir_e59_r; })) || (({ int64_t alir_e60_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"restrict")))))))); int64_t alir_e60_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e60_r = (alir_e60_0  == alir_e60_1); alir_e60_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e61_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"return")))))))); int64_t alir_e61_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e61_r = (alir_e61_0  == alir_e61_1); alir_e61_r; })) || (({ int64_t alir_e62_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"short")))))))); int64_t alir_e62_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e62_r = (alir_e62_0  == alir_e62_1); alir_e62_r; })) || (({ int64_t alir_e63_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"signed")))))))); int64_t alir_e63_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e63_r = (alir_e63_0  == alir_e63_1); alir_e63_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e64_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"sizeof")))))))); int64_t alir_e64_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e64_r = (alir_e64_0  == alir_e64_1); alir_e64_r; })) || (({ int64_t alir_e65_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"static")))))))); int64_t alir_e65_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e65_r = (alir_e65_0  == alir_e65_1); alir_e65_r; })) || (({ int64_t alir_e66_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"struct")))))))); int64_t alir_e66_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e66_r = (alir_e66_0  == alir_e66_1); alir_e66_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e67_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"switch")))))))); int64_t alir_e67_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e67_r = (alir_e67_0  == alir_e67_1); alir_e67_r; })) || (({ int64_t alir_e68_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"typedef")))))))); int64_t alir_e68_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e68_r = (alir_e68_0  == alir_e68_1); alir_e68_r; })) || (({ int64_t alir_e69_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"union")))))))); int64_t alir_e69_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e69_r = (alir_e69_0  == alir_e69_1); alir_e69_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e70_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"unsigned")))))))); int64_t alir_e70_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e70_r = (alir_e70_0  == alir_e70_1); alir_e70_r; })) || (({ int64_t alir_e71_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"void")))))))); int64_t alir_e71_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e71_r = (alir_e71_0  == alir_e71_1); alir_e71_r; })) || (({ int64_t alir_e72_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"volatile")))))))); int64_t alir_e72_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e72_r = (alir_e72_0  == alir_e72_1); alir_e72_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e73_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"while")))))))); int64_t alir_e73_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e73_r = (alir_e73_0  == alir_e73_1); alir_e73_r; })) || (({ int64_t alir_e74_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Bool")))))))); int64_t alir_e74_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e74_r = (alir_e74_0  == alir_e74_1); alir_e74_r; })) || (({ int64_t alir_e75_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Complex")))))))); int64_t alir_e75_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e75_r = (alir_e75_0  == alir_e75_1); alir_e75_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e76_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Imaginary")))))))); int64_t alir_e76_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e76_r = (alir_e76_0  == alir_e76_1); alir_e76_r; })) || (({ int64_t alir_e77_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"main")))))))); int64_t alir_e77_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e77_r = (alir_e77_0  == alir_e77_1); alir_e77_r; })) || (({ int64_t alir_e78_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"printf")))))))); int64_t alir_e78_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e78_r = (alir_e78_0  == alir_e78_1); alir_e78_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e79_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fprintf")))))))); int64_t alir_e79_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e79_r = (alir_e79_0  == alir_e79_1); alir_e79_r; })) || (({ int64_t alir_e80_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fopen")))))))); int64_t alir_e80_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e80_r = (alir_e80_0  == alir_e80_1); alir_e80_r; })) || (({ int64_t alir_e81_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fclose")))))))); int64_t alir_e81_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e81_r = (alir_e81_0  == alir_e81_1); alir_e81_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e82_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fgetc")))))))); int64_t alir_e82_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e82_r = (alir_e82_0  == alir_e82_1); alir_e82_r; })) || (({ int64_t alir_e83_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fputc")))))))); int64_t alir_e83_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e83_r = (alir_e83_0  == alir_e83_1); alir_e83_r; })) || (({ int64_t alir_e84_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fputs")))))))); int64_t alir_e84_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e84_r = (alir_e84_0  == alir_e84_1); alir_e84_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e85_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"strlen")))))))); int64_t alir_e85_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e85_r = (alir_e85_0  == alir_e85_1); alir_e85_r; })) || (({ int64_t alir_e86_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"exit")))))))); int64_t alir_e86_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e86_r = (alir_e86_0  == alir_e86_1); alir_e86_r; })) || (({ int64_t alir_e87_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"malloc")))))))); int64_t alir_e87_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e87_r = (alir_e87_0  == alir_e87_1); alir_e87_r; })))) {
return ((((1LL))));
}
if (((({ int64_t alir_e88_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"free")))))))); int64_t alir_e88_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e88_r = (alir_e88_0  == alir_e88_1); alir_e88_r; })) || (({ int64_t alir_e89_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"NULL")))))))); int64_t alir_e89_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e89_r = (alir_e89_0  == alir_e89_1); alir_e89_r; })))) {
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_bind_sym(int64_t u_idx, int64_t u_ty) {
    (void)u_idx;
    (void)u_ty;
int64_t u_k = 0;
int64_t u_done = 0;
if (((({ int64_t alir_e90_0 = (int64_t)(intptr_t)((u_is_c_reserved_name(((((u_idx))))))); int64_t alir_e90_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e90_r = (alir_e90_0  == alir_e90_1); alir_e90_r; })))) {
(void)(((((u_tpos)))) = ((((u_idx)))));
(void)(((((u_fail(((((((int64_t)(intptr_t)"name is reserved\n")))))))))));
}
if (((((u_scope_depth) == (0LL)) && (({ int64_t alir_c91_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c91_1 = (0LL); (alir_c91_0  >= alir_c91_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
(void)(((((u_done)))) = ((((0LL)))));
while (((((u_k >= 0LL)) && ((u_done) == (0LL))))) {
if (((((u_sym_depth[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))]) != (u_scope_depth))))) {
(void)(((((u_done)))) = ((((1LL)))));
} else {
if (((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx)))))))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"variable already declared in this scope\n")))))))))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
}
if (((((u_sym_count >= 8192LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many variables\n")))))))))));
}
(void)(((((u_sym_tok[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))) = ((((u_idx)))));
(void)(((((u_sym_ty[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_ty)/sizeof(u_sym_ty[0])))])))) = ((((u_ty)))));
(void)(((((u_sym_depth[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))])))) = ((((u_scope_depth)))));
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((0LL)))));
(void)(((((u_sym_count)))) = ((((alir_addsub(u_sym_count, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_enter_scope(void) {
if (((((u_scope_depth >= 128LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"block nesting too deep\n")))))))))));
}
(void)(((((u_scope_depth)))) = ((((alir_addsub(u_scope_depth, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_leave_scope(void) {
while (((((u_sym_count > 0LL)) && ((u_sym_depth[alir_idx((int64_t)(((((alir_addsub(u_sym_count, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))]) == (u_scope_depth))))) {
(void)(((((u_sym_count)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
}
(void)(((((u_scope_depth)))) = ((((alir_addsub(u_scope_depth, (int64_t)1, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_fn_slot(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_fn_count))))) {
if (((((u_token_text_equal(((((u_fn_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_fn_tok)/sizeof(u_fn_tok[0])))])))), ((((u_idx)))))))))) {
return ((((u_k))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_fn_register(int64_t u_name_idx, int64_t u_ret, int64_t u_np) {
    (void)u_name_idx;
    (void)u_ret;
    (void)u_np;
int64_t u_k = 0;
if (((({ int64_t alir_e92_0 = (int64_t)(intptr_t)((u_is_builtin_name(((((u_name_idx))))))); int64_t alir_e92_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e92_r = (alir_e92_0  == alir_e92_1); alir_e92_r; })) || (({ int64_t alir_e93_0 = (int64_t)(intptr_t)((u_is_c_reserved_name(((((u_name_idx))))))); int64_t alir_e93_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e93_r = (alir_e93_0  == alir_e93_1); alir_e93_r; })))) {
(void)(((((u_tpos)))) = ((((u_name_idx)))));
(void)(((((u_fail(((((((int64_t)(intptr_t)"function name is reserved\n")))))))))));
}
if ((((({ int64_t alir_c94_0 = (u_fn_slot(((((u_name_idx)))))); int64_t alir_c94_1 = (0LL); (alir_c94_0  >= alir_c94_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: function already declared\n")))))))))));
}
if (((((u_fn_count >= 512LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many functions\n")))))))))));
}
(void)(((((u_fn_tok[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_tok)/sizeof(u_fn_tok[0])))])))) = ((((u_name_idx)))));
(void)(((((u_fn_ret[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))])))) = ((((u_ret)))));
(void)(((((u_fn_np[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))) = ((((u_np)))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_np))))) {
(void)(((((u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_fn_count, (int64_t)0, 16LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))])))) = ((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))])))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_fn_ext[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_ext)/sizeof(u_fn_ext[0])))])))) = ((((u_sig_extern)))));
(void)(((((u_fn_count)))) = ((((alir_addsub(u_fn_count, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_need_int(int64_t u_what) {
    (void)u_what;
if (((((u_last_type) != (1LL))))) {
(void)(((((u_fail(((((u_what))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_need_teks(int64_t u_what) {
    (void)u_what;
if (((((u_last_type) != (2LL))))) {
(void)(((((u_fail(((((u_what))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_need_array(int64_t u_what) {
    (void)u_what;
if (((((u_last_type) != (3LL))))) {
(void)(((((u_fail(((((u_what))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_need_bool(int64_t u_what) {
    (void)u_what;
if (((((u_last_type) != (4LL))))) {
(void)(((((u_fail(((((u_what))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_need_ptr(int64_t u_what) {
    (void)u_what;
if (((((u_last_type) != (5LL))))) {
(void)(((((u_fail(((((u_what))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_need_daftar(int64_t u_what) {
    (void)u_what;
if (((((u_last_type) != (6LL))))) {
(void)(((((u_fail(((((u_what))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_need_cond(int64_t u_what) {
    (void)u_what;
if (((((u_last_type) != (1LL)) && ((u_last_type) != (4LL))))) {
(void)(((((u_fail(((((u_what))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_li_scan(int64_t u_p) {
    (void)u_p;
int64_t u_neg = 0;
int64_t u_v = 0;
int64_t u_q = 0;
(void)(((((u_neg)))) = ((((0LL)))));
while (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL))))) {
(void)(((((u_neg)))) = ((((alir_addsub(1LL, (int64_t)1, u_neg))))));
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
(void)(((((u_q)))) = ((((u_li_scan(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_li_ok) == (0LL))))) {
return ((((u_q))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL))))) {
(void)(((((u_li_ok)))) = ((((0LL)))));
return ((((u_q))));
}
(void)(((((u_p)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
if (((((u_li_ok) == (2LL))))) {
return ((((u_p))));
}
(void)(((((u_v)))) = ((((u_li_val)))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL))))) {
if (((((u_tmin[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))))) {
if (((((u_neg) == (0LL))))) {
(void)(((((u_li_ok)))) = ((((2LL)))));
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
(void)(((((u_li_val)))) = ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))));
(void)(((((u_li_ok)))) = ((((1LL)))));
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else {
(void)(((((u_li_ok)))) = ((((0LL)))));
return ((((u_p))));
}

if (((((u_neg) == (1LL))))) {
if (((((u_v) == ((((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))))))))) {
(void)(((((u_li_ok)))) = ((((2LL)))));
return ((((u_p))));
}
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
(void)(((((u_li_ok)))) = ((((1LL)))));
(void)(((((u_li_val)))) = ((((u_v)))));
return ((((u_p))));
    return 0;
}

int64_t u_cc_primary(int64_t u_p) {
    (void)u_p;
int64_t u_neg = 0;
int64_t u_v = 0;
(void)(((((u_neg)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL))))) {
(void)(((((u_neg)))) = ((((1LL)))));
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
(void)(((((u_p)))) = ((((u_cc_expr(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((u_p))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL))))) {
(void)(((((u_cc_ok)))) = ((((0LL)))));
return ((((u_p))));
}
if (((((u_neg) == (1LL))))) {
(void)(((((u_cc_val)))) = ((((alir_addsub(0LL, (int64_t)1, u_cc_val))))));
}
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))))) {
(void)(((((u_cc_ok)))) = ((((0LL)))));
return ((((u_p))));
}
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
if (((((u_v < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_v > 1000000000LL))))) {
(void)(((((u_cc_ok)))) = ((((0LL)))));
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
if (((((u_neg) == (1LL))))) {
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
(void)(((((u_cc_val)))) = ((((u_v)))));
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
    return 0;
}

int64_t u_cc_expr(int64_t u_p) {
    (void)u_p;
int64_t u_op = 0;
int64_t u_sign = 0;
int64_t u_sum = 0;
int64_t u_term = 0;
int64_t u_rhs = 0;
int64_t u_done = 0;
(void)(((((u_p)))) = ((((u_cc_primary(((((u_p))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_term)))) = ((((u_cc_val)))));
(void)(((((u_sum)))) = ((((0LL)))));
(void)(((((u_sign)))) = ((((1LL)))));
(void)(((((u_done)))) = ((((0LL)))));
while (((((u_done) == (0LL))))) {
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_op) == (6LL))))) {
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_rhs)))) = ((((u_cc_val)))));
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)0, u_rhs))))));
if (((((u_term < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_term > 1000000000LL))))) {
(void)(((((u_cc_ok)))) = ((((0LL)))));
return ((((u_p))));
}
} else if (((((u_op) == (7LL))))) {
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_rhs)))) = ((((u_cc_val)))));
if (((((u_rhs) == (0LL))))) {
(void)(((((u_cc_ok)))) = ((((0LL)))));
return ((((u_p))));
}
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)1, u_rhs))))));
if (((((u_term < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_term > 1000000000LL))))) {
(void)(((((u_cc_ok)))) = ((((0LL)))));
return ((((u_p))));
}
} else if (((((u_op) == (8LL))))) {
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_rhs)))) = ((((u_cc_val)))));
if (((((u_rhs) == (0LL))))) {
(void)(((((u_cc_ok)))) = ((((0LL)))));
return ((((u_p))));
}
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)2, u_rhs))))));
} else if (((((u_op) == (4LL))))) {
(void)(((((u_sum)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_term)))) = ((((u_cc_val)))));
(void)(((((u_sign)))) = ((((1LL)))));
} else if (((((u_op) == (5LL))))) {
(void)(((((u_sum)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_term)))) = ((((u_cc_val)))));
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
(void)(((((u_done)))) = ((((1LL)))));
}




}
(void)(((((u_cc_val)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
return ((((u_p))));
    return 0;
}

int64_t u_check_static_index(int64_t u_name_idx, int64_t u_size) {
    (void)u_name_idx;
    (void)u_size;
int64_t u_p = 0;
(void)(((((u_cc_index_hit)))) = ((((0LL)))));
if (((((u_size < 0LL))))) {
return ((((0LL))));
}
(void)(((((u_li_ok)))) = ((((0LL)))));
(void)(((((u_li_val)))) = ((((0LL)))));
(void)(((((u_p)))) = ((((u_li_scan(((((u_tpos))))))))));
if (((((u_li_ok) != (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (23LL))))) {
if (((((u_li_ok) == (2LL))) || (((u_li_val < 0LL))) || (((u_li_val >= u_size))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"constant array index out of range\n")))))))))));
}
(void)(((((u_cc_index_hit)))) = ((((1LL)))));
(void)(((((u_cc_index_val)))) = ((((u_li_val)))));
return ((((0LL))));
}
(void)(((((u_cc_ok)))) = ((((1LL)))));
(void)(((((u_p)))) = ((((u_cc_expr(((((u_tpos))))))))));
if (((((u_cc_ok) == (0LL))))) {
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (23LL))))) {
return ((((0LL))));
}
if (((((u_cc_val < 0LL))) || (((u_cc_val >= u_size))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"constant array index out of range\n")))))))))));
}
(void)(((((u_cc_index_hit)))) = ((((1LL)))));
(void)(((((u_cc_index_val)))) = ((((u_cc_val)))));
return ((((0LL))));
    return 0;
}

int64_t u_rng_slot(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
if (((((u_scope_depth) == (0LL)) && (({ int64_t alir_c95_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c95_1 = (0LL); (alir_c95_0  >= alir_c95_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
while (((((u_k >= 0LL))))) {
if (((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx)))))))))) {
return ((((u_k))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_rng_clear(void) {
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_sym_count))))) {
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((0LL)))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_rng_set(int64_t u_idx, int64_t u_value) {
    (void)u_idx;
    (void)u_value;
int64_t u_s = 0;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
if (((((u_s >= 0LL))))) {
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((1LL)))));
(void)(((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))) = ((((u_value)))));
}
return ((((0LL))));
    return 0;
}

int64_t u_rng_unset(int64_t u_idx) {
    (void)u_idx;
int64_t u_s = 0;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
if (((((u_s >= 0LL))))) {
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((0LL)))));
}
return ((((0LL))));
    return 0;
}

int64_t u_rng_get(int64_t u_idx) {
    (void)u_idx;
int64_t u_s = 0;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
if (((((u_s >= 0LL)) && ((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]) == (1LL))))) {
(void)(((((u_rng_last)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_rng_const_until(int64_t u_start, int64_t u_terminator) {
    (void)u_start;
    (void)u_terminator;
int64_t u_p = 0;
(void)(((((u_cc_ok)))) = ((((1LL)))));
(void)(((((u_p)))) = ((((u_cc_expr(((((u_start))))))))));
if (((((u_cc_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (u_terminator))))) {
(void)(((((u_rng_last)))) = ((((u_cc_val)))));
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_lp_drop(int64_t u_idx) {
    (void)u_idx;
int64_t u_s = 0;
int64_t u_k = 0;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
while (((((u_k >= 0LL))))) {
if (((((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s))) || (((u_lp_bound[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))]) == (u_s))))) {
(void)(((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))])))) = ((((0LL)))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_iv_edge(void) {
if (((((u_iv_lo < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_iv_hi > 1000000000LL))))) {
(void)(((((u_iv_ok)))) = ((((0LL)))));
}
return ((((0LL))));
    return 0;
}

int64_t u_iv_add(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_alo, (int64_t)0, u_blo))))));
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_ahi, (int64_t)0, u_bhi))))));
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_sub(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_alo, (int64_t)1, u_bhi))))));
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_ahi, (int64_t)1, u_blo))))));
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_mul(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
int64_t u_p1 = 0;
int64_t u_p2 = 0;
int64_t u_p3 = 0;
int64_t u_p4 = 0;
int64_t u_mn = 0;
int64_t u_mx = 0;
(void)(((((u_p1)))) = ((((alir_muldivmod(u_alo, (int64_t)0, u_blo))))));
(void)(((((u_p2)))) = ((((alir_muldivmod(u_alo, (int64_t)0, u_bhi))))));
(void)(((((u_p3)))) = ((((alir_muldivmod(u_ahi, (int64_t)0, u_blo))))));
(void)(((((u_p4)))) = ((((alir_muldivmod(u_ahi, (int64_t)0, u_bhi))))));
(void)(((((u_mn)))) = ((((u_p1)))));
(void)(((((u_mx)))) = ((((u_p1)))));
if (((((u_p2 < u_mn))))) {
(void)(((((u_mn)))) = ((((u_p2)))));
}
if (((((u_p2 > u_mx))))) {
(void)(((((u_mx)))) = ((((u_p2)))));
}
if (((((u_p3 < u_mn))))) {
(void)(((((u_mn)))) = ((((u_p3)))));
}
if (((((u_p3 > u_mx))))) {
(void)(((((u_mx)))) = ((((u_p3)))));
}
if (((((u_p4 < u_mn))))) {
(void)(((((u_mn)))) = ((((u_p4)))));
}
if (((((u_p4 > u_mx))))) {
(void)(((((u_mx)))) = ((((u_p4)))));
}
(void)(((((u_iv_lo)))) = ((((u_mn)))));
(void)(((((u_iv_hi)))) = ((((u_mx)))));
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_div(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
if (((((u_blo) != (u_bhi))) || (((u_blo <= 0LL))))) {
(void)(((((u_iv_ok)))) = ((((0LL)))));
return ((((0LL))));
}
(void)(((((u_iv_lo)))) = ((((alir_muldivmod(u_alo, (int64_t)1, u_blo))))));
(void)(((((u_iv_hi)))) = ((((alir_muldivmod(u_ahi, (int64_t)1, u_bhi))))));
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_mod(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
int64_t u_c = 0;
if (((((u_blo) != (u_bhi))) || (((u_blo <= 0LL))))) {
(void)(((((u_iv_ok)))) = ((((0LL)))));
return ((((0LL))));
}
(void)(((((u_c)))) = ((((u_blo)))));
if (((((u_c) == (1LL))))) {
(void)(((((u_iv_lo)))) = ((((0LL)))));
(void)(((((u_iv_hi)))) = ((((0LL)))));
return ((((0LL))));
}
if (((((u_alo >= 0LL))))) {
(void)(((((u_iv_lo)))) = ((((0LL)))));
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_c, (int64_t)1, 1LL))))));
} else if (((((u_ahi <= 0LL))))) {
(void)(((((u_iv_lo)))) = ((((alir_addsub(0LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 1LL))))))))))));
(void)(((((u_iv_hi)))) = ((((0LL)))));
} else {
(void)(((((u_iv_lo)))) = ((((alir_addsub(0LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 1LL))))))))))));
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_c, (int64_t)1, 1LL))))));
}

return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_ident(int64_t u_tok) {
    (void)u_tok;
int64_t u_s = 0;
int64_t u_k = 0;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_tok))))))))));
if (((((u_s < 0LL))))) {
return ((((0LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
while (((((u_k >= 0LL))))) {
if (((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]) == (1LL)) && ((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s))))) {
if (((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (1LL))))) {
if (((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL))))) {
(void)(((((u_iv_lo)))) = ((((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))));
} else {
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))], (int64_t)0, 1LL))))));
}
(void)(((((u_iv_hi)))) = ((((u_lp_start[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))));
} else {
(void)(((((u_iv_lo)))) = ((((u_lp_start[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))));
if (((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL))))) {
(void)(((((u_iv_hi)))) = ((((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))));
} else {
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))], (int64_t)1, 1LL))))));
}
}
(void)(((((u_iv_edge())))));
if (((((u_iv_ok) == (0LL))))) {
return ((((0LL))));
}
return ((((1LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
if (((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]) == (1LL))))) {
(void)(((((u_iv_lo)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
(void)(((((u_iv_hi)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
(void)(((((u_iv_edge())))));
if (((((u_iv_ok) == (0LL))))) {
return ((((0LL))));
}
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_iv_primary(int64_t u_p) {
    (void)u_p;
int64_t u_neg = 0;
int64_t u_v = 0;
int64_t u_lo = 0;
int64_t u_hi = 0;
(void)(((((u_neg)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL))))) {
(void)(((((u_neg)))) = ((((1LL)))));
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
(void)(((((u_p)))) = ((((u_iv_expr(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL))))) {
(void)(((((u_iv_ok)))) = ((((0LL)))));
return ((((u_p))));
}
if (((((u_neg) == (1LL))))) {
(void)(((((u_lo)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_hi))))));
(void)(((((u_hi)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_lo))))));
(void)(((((u_iv_lo)))) = ((((u_lo)))));
(void)(((((u_iv_hi)))) = ((((u_hi)))));
}
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL))))) {
if (((({ int64_t alir_e96_0 = (int64_t)(intptr_t)((u_iv_ident(((((u_p))))))); int64_t alir_e96_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e96_r = (alir_e96_0  == alir_e96_1); alir_e96_r; })))) {
(void)(((((u_iv_ok)))) = ((((0LL)))));
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
if (((((u_neg) == (1LL))))) {
(void)(((((u_lo)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_hi))))));
(void)(((((u_hi)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_lo))))));
(void)(((((u_iv_lo)))) = ((((u_lo)))));
(void)(((((u_iv_hi)))) = ((((u_hi)))));
}
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))))) {
(void)(((((u_iv_ok)))) = ((((0LL)))));
return ((((u_p))));
}
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
if (((((u_v < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_v > 1000000000LL))))) {
(void)(((((u_iv_ok)))) = ((((0LL)))));
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
if (((((u_neg) == (1LL))))) {
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
(void)(((((u_iv_lo)))) = ((((u_v)))));
(void)(((((u_iv_hi)))) = ((((u_v)))));
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
    return 0;
}

int64_t u_iv_expr(int64_t u_p) {
    (void)u_p;
int64_t u_op = 0;
int64_t u_done = 0;
int64_t u_sign = 0;
int64_t u_tlo = 0;
int64_t u_thi = 0;
int64_t u_slo = 0;
int64_t u_shi = 0;
int64_t u_rlo = 0;
int64_t u_rhi = 0;
(void)(((((u_p)))) = ((((u_iv_primary(((((u_p))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
(void)(((((u_thi)))) = ((((u_iv_hi)))));
(void)(((((u_slo)))) = ((((0LL)))));
(void)(((((u_shi)))) = ((((0LL)))));
(void)(((((u_sign)))) = ((((1LL)))));
(void)(((((u_done)))) = ((((0LL)))));
while (((((u_done) == (0LL))))) {
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_op) == (6LL))))) {
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
(void)(((((u_iv_mul(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if (((((u_op) == (7LL))))) {
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
(void)(((((u_iv_div(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if (((((u_op) == (8LL))))) {
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
(void)(((((u_iv_mod(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if (((((u_op) == (4LL))))) {
if (((((u_sign) == (1LL))))) {
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
(void)(((((u_slo)))) = ((((u_iv_lo)))));
(void)(((((u_shi)))) = ((((u_iv_hi)))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
(void)(((((u_thi)))) = ((((u_iv_hi)))));
(void)(((((u_sign)))) = ((((1LL)))));
} else if (((((u_op) == (5LL))))) {
if (((((u_sign) == (1LL))))) {
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
(void)(((((u_slo)))) = ((((u_iv_lo)))));
(void)(((((u_shi)))) = ((((u_iv_hi)))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_iv_ok) == (0LL))))) {
return ((((u_p))));
}
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
(void)(((((u_thi)))) = ((((u_iv_hi)))));
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
(void)(((((u_done)))) = ((((1LL)))));
}




}
if (((((u_sign) == (1LL))))) {
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
return ((((u_p))));
    return 0;
}

int64_t u_iv_safe(int64_t u_start, int64_t u_size) {
    (void)u_start;
    (void)u_size;
int64_t u_p = 0;
(void)(((((u_iv_ok)))) = ((((1LL)))));
(void)(((((u_p)))) = ((((u_iv_expr(((((u_start))))))))));
if (((((u_iv_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (23LL)) && ((u_iv_lo >= 0LL)) && ((u_iv_hi < u_size))))) {
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_body_open_after(int64_t u_p) {
    (void)u_p;
int64_t u_d = 0;
int64_t u_q = 0;
(void)(((((u_d)))) = ((((0LL)))));
(void)(((((u_q)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
while (((((u_q < u_tcount))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
(void)(((((u_d)))) = ((((alir_addsub(u_d, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL))))) {
(void)(((((u_d)))) = ((((alir_addsub(u_d, (int64_t)1, 1LL))))));
if (((((u_d) == (0LL))))) {
return ((((alir_addsub(u_q, (int64_t)0, 1LL)))));
}
}

(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_body_safe_for_tracking(int64_t u_open, int64_t u_v, int64_t u_b, int64_t u_desc) {
    (void)u_open;
    (void)u_v;
    (void)u_b;
    (void)u_desc;
int64_t u_p = 0;
int64_t u_q = 0;
int64_t u_depth = 0;
if (((((u_open < 0LL))))) {
return ((((0LL))));
}
(void)(((((u_depth)))) = ((((1LL)))));
(void)(((((u_p)))) = ((((alir_addsub(u_open, (int64_t)0, 1LL))))));
while (((((u_depth > 0LL)) && ((u_p < u_tcount))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else {
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
return ((((0LL))));
}
(void)(((((u_q)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
while (((((u_q < u_tcount)) && ((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL))))) {
(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL))))) {
if (((({ int64_t alir_e97_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_v))))))); int64_t alir_e97_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e97_r = (alir_e97_0  == alir_e97_1); alir_e97_r; })))) {
if (((((u_q) != (alir_addsub(u_p, (int64_t)0, 1LL)))) || (((u_depth) != (1LL))))) {
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))) || (({ int64_t alir_e98_0 = (int64_t)(intptr_t)((u_token_text_equal(((((alir_addsub(u_p, (int64_t)0, 2LL))))), ((((u_v))))))); int64_t alir_e98_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e98_r = (alir_e98_0  == alir_e98_1); alir_e98_r; })))) {
return ((((0LL))));
}
if (((((u_desc) == (1LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (5LL))))) {
return ((((0LL))));
}
} else {
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (4LL))))) {
return ((((0LL))));
}
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))) || (((u_tval[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]) != (1LL))) || (((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))))) {
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 5LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL))))) {
return ((((0LL))));
}
}
if (((((u_b >= 0LL)) && ({ int64_t alir_e99_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_b))))))); int64_t alir_e99_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e99_r = (alir_e99_0  == alir_e99_1); alir_e99_r; })))) {
return ((((0LL))));
}
}
}
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}

}
return ((((1LL))));
    return 0;
}

int64_t u_lp_enter(void) {
int64_t u_v = 0;
int64_t u_b = 0;
int64_t u_limit = 0;
int64_t u_start = 0;
int64_t u_s = 0;
int64_t u_bs = 0;
int64_t u_desc = 0;
int64_t u_open_tok = 0;
if (((((u_lp_count >= 64LL))))) {
return ((((0LL))));
}
(void)(((((u_v)))) = ((((alir_addsub(u_tpos, (int64_t)0, 2LL))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_v))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))))) {
return ((((0LL))));
}
if (((({ int64_t alir_e100_0 = (int64_t)(intptr_t)((u_lookup_sym(((((u_v))))))); int64_t alir_e100_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e100_r = (alir_e100_0  != alir_e100_1); alir_e100_r; })))) {
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (9LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (11LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (10LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (12LL))))) {
return ((((0LL))));
}
(void)(((((u_desc)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL))))) {
(void)(((((u_desc)))) = ((((1LL)))));
}
(void)(((((u_b)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
if (((({ int64_t alir_e101_0 = (int64_t)(intptr_t)((u_rng_const_until(((((alir_addsub(u_v, (int64_t)0, 2LL))))), ((((19LL))))))); int64_t alir_e101_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e101_r = (alir_e101_0  == alir_e101_1); alir_e101_r; })))) {
(void)(((((u_limit)))) = ((((u_rng_last)))));
} else if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)) && ({ int64_t alir_e102_0 = (int64_t)(intptr_t)((u_rng_get(((((alir_addsub(u_v, (int64_t)0, 2LL)))))))); int64_t alir_e102_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e102_r = (alir_e102_0  == alir_e102_1); alir_e102_r; })))) {
(void)(((((u_limit)))) = ((((u_rng_last)))));
(void)(((((u_b)))) = ((((alir_addsub(u_v, (int64_t)0, 2LL))))));
} else {
return ((((0LL))));
}

if (((((u_limit < 0LL))))) {
return ((((0LL))));
}
if (((({ int64_t alir_e103_0 = (int64_t)(intptr_t)((u_rng_get(((((u_v))))))); int64_t alir_e103_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e103_r = (alir_e103_0  == alir_e103_1); alir_e103_r; })))) {
return ((((0LL))));
}
(void)(((((u_start)))) = ((((u_rng_last)))));
if (((((u_start < 0LL))))) {
return ((((0LL))));
}
if (((((u_desc) == (1LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))))) {
if (((((u_start <= u_limit))))) {
return ((((0LL))));
}
} else {
if (((((u_start < u_limit))))) {
return ((((0LL))));
}
}
} else if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))))) {
if (((((u_start >= u_limit))))) {
return ((((0LL))));
}
} else {
if (((((u_start > u_limit))))) {
return ((((0LL))));
}
}

(void)(((((u_open_tok)))) = ((((u_body_open_after(((((u_tpos))))))))));
if (((({ int64_t alir_e104_0 = (int64_t)(intptr_t)((u_body_safe_for_tracking(((((u_open_tok)))), ((((u_v)))), ((((u_b)))), ((((u_desc))))))); int64_t alir_e104_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e104_r = (alir_e104_0  == alir_e104_1); alir_e104_r; })))) {
return ((((0LL))));
}
(void)(((((u_s)))) = ((((u_rng_slot(((((u_v))))))))));
(void)(((((u_bs)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
if (((((u_b >= 0LL))))) {
(void)(((((u_bs)))) = ((((u_rng_slot(((((u_b))))))))));
}
(void)(((((u_lp_slot[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))])))) = ((((u_s)))));
(void)(((((u_lp_bound[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))])))) = ((((u_bs)))));
(void)(((((u_lp_start[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))) = ((((u_start)))));
(void)(((((u_lp_limit[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))) = ((((u_limit)))));
(void)(((((u_lp_desc[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))])))) = ((((u_desc)))));
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL))))) {
(void)(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))])))) = ((((1LL)))));
} else {
(void)(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))])))) = ((((0LL)))));
}
(void)(((((u_lp_on[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))])))) = ((((1LL)))));
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)0, 1LL))))));
return ((((1LL))));
    return 0;
}

int64_t u_guard_take(int64_t u_p) {
    (void)u_p;
int64_t u_op = 0;
int64_t u_val = 0;
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_op) != (9LL)) && ((u_op) != (10LL)) && ((u_op) != (11LL)) && ((u_op) != (12LL))))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
(void)(((((u_val)))) = ((((u_tval[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
if (((((u_val < 0LL))) || (((u_val > 1000000000LL))))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (15LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL))))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
if (((((u_gd_any) == (0LL))))) {
(void)(((((u_gd_any)))) = ((((1LL)))));
(void)(((((u_gd_tok)))) = ((((u_p)))));
(void)(((((u_gd_lo)))) = ((((alir_addsub(0LL, (int64_t)1, 1000000000LL))))));
(void)(((((u_gd_hi)))) = ((((1000000000LL)))));
} else if (((({ int64_t alir_e105_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_gd_tok))))))); int64_t alir_e105_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e105_r = (alir_e105_0  == alir_e105_1); alir_e105_r; })))) {
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}

if (((((u_op) == (9LL))))) {
if (((((alir_addsub(u_val, (int64_t)1, 1LL) < u_gd_hi))))) {
(void)(((((u_gd_hi)))) = ((((alir_addsub(u_val, (int64_t)1, 1LL))))));
}
} else if (((((u_op) == (11LL))))) {
if (((((u_val < u_gd_hi))))) {
(void)(((((u_gd_hi)))) = ((((u_val)))));
}
} else if (((((u_op) == (10LL))))) {
if (((((alir_addsub(u_val, (int64_t)0, 1LL) > u_gd_lo))))) {
(void)(((((u_gd_lo)))) = ((((alir_addsub(u_val, (int64_t)0, 1LL))))));
}
} else if (((((u_val > u_gd_lo))))) {
(void)(((((u_gd_lo)))) = ((((u_val)))));
}



return ((((alir_addsub(u_p, (int64_t)0, 3LL)))));
    return 0;
}

int64_t u_cond_has_top_or(int64_t u_start) {
    (void)u_start;
int64_t u_q = 0;
int64_t u_depth = 0;
(void)(((((u_q)))) = ((((u_start)))));
(void)(((((u_depth)))) = ((((1LL)))));
while (((((u_q < u_tcount)) && ((u_depth > 0LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
if (((((u_depth) == (0LL))))) {
return ((((0LL))));
}
} else if (((((u_depth) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (16LL))))) {
return ((((1LL))));
}


(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
return ((((1LL))));
    return 0;
}

int64_t u_lp_guard_push(void) {
int64_t u_p = 0;
int64_t u_n = 0;
(void)(((((u_p)))) = ((((alir_addsub(u_tpos, (int64_t)0, 2LL))))));
(void)(((((u_gd_any)))) = ((((0LL)))));
(void)(((((u_gd_tok)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_gd_lo)))) = ((((0LL)))));
(void)(((((u_gd_hi)))) = ((((0LL)))));
(void)(((((u_n)))) = ((((u_guard_take(((((u_p))))))))));
if (((((u_n >= 0LL))))) {
(void)(((((u_p)))) = ((((u_n)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL))))) {
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_n >= 0LL))))) {
(void)(((((u_p)))) = ((((u_n)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL))))) {
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
if (((((u_n >= 0LL))))) {
(void)(((((u_p)))) = ((((u_n)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL))))) {
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
}
}
}
}
}
}
if (((({ int64_t alir_e106_0 = (int64_t)(intptr_t)((u_cond_has_top_or(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))))); int64_t alir_e106_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e106_r = (alir_e106_0  == alir_e106_1); alir_e106_r; })))) {
return ((((0LL))));
}
if (((((u_gd_any) == (1LL)) && ((u_gd_lo >= 0LL)) && ((u_gd_hi >= u_gd_lo)) && ((u_gd_hi <= 1000000000LL)) && ((u_lp_count < 64LL))))) {
(void)(((((u_lp_slot[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))])))) = ((((u_rng_slot(((((u_gd_tok))))))))));
(void)(((((u_lp_bound[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))])))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_lp_start[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))) = ((((u_gd_lo)))));
(void)(((((u_lp_limit[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))) = ((((u_gd_hi)))));
(void)(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))])))) = ((((1LL)))));
(void)(((((u_lp_desc[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))])))) = ((((0LL)))));
(void)(((((u_lp_on[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))])))) = ((((1LL)))));
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)0, 1LL))))));
return ((((1LL))));
}
return ((((0LL))));
    return 0;
}

int64_t u_advance(void) {
int64_t u_k = 0;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
return ((((u_k))));
    return 0;
}

int64_t u_expect(int64_t u_kind) {
    (void)u_kind;
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (u_kind))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"syntax error\n")))))))))));
}
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_scan_call(int64_t u_start) {
    (void)u_start;
int64_t u_p = 0;
int64_t u_depth = 0;
int64_t u_argc = 0;
int64_t u_arg_start = 0;
int64_t u_k = 0;
int64_t u_done = 0;
(void)(((((u_scan_argc)))) = ((((0LL)))));
(void)(((((u_scan_any)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_start))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL))))) {
return ((((0LL))));
}
(void)(((((u_p)))) = ((((u_start)))));
(void)(((((u_depth)))) = ((((0LL)))));
(void)(((((u_argc)))) = ((((0LL)))));
(void)(((((u_arg_start)))) = ((((u_start)))));
(void)(((((u_done)))) = ((((0LL)))));
while (((((u_done) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL))))) {
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_k) == (18LL))) || (((u_k) == (22LL))) || (((u_k) == (20LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if (((((u_k) == (23LL))) || (((u_k) == (21LL))))) {
if (((((u_depth > 0LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
} else {
(void)(((((u_done)))) = ((((1LL)))));
(void)(((((u_argc)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
} else if (((((u_k) == (19LL))))) {
if (((((u_depth) == (0LL))))) {
if (((((u_argc < 64LL))))) {
(void)(((((u_scan_s[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))])))) = ((((u_arg_start)))));
(void)(((((u_scan_e[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))])))) = ((((u_p)))));
if (((({ int64_t alir_e107_0 = (int64_t)(intptr_t)((u_span_has_call(((((u_arg_start)))), ((((u_p))))))); int64_t alir_e107_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e107_r = (alir_e107_0  == alir_e107_1); alir_e107_r; })))) {
(void)(((((u_scan_any)))) = ((((1LL)))));
}
}
(void)(((((u_argc)))) = ((((alir_addsub(u_argc, (int64_t)0, 1LL))))));
(void)(((((u_done)))) = ((((1LL)))));
} else {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
} else if (((((u_k) == (24LL)) && ((u_depth) == (0LL))))) {
if (((((u_argc < 64LL))))) {
(void)(((((u_scan_s[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))])))) = ((((u_arg_start)))));
(void)(((((u_scan_e[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))])))) = ((((u_p)))));
if (((({ int64_t alir_e108_0 = (int64_t)(intptr_t)((u_span_has_call(((((u_arg_start)))), ((((u_p))))))); int64_t alir_e108_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e108_r = (alir_e108_0  == alir_e108_1); alir_e108_r; })))) {
(void)(((((u_scan_any)))) = ((((1LL)))));
}
}
(void)(((((u_argc)))) = ((((alir_addsub(u_argc, (int64_t)0, 1LL))))));
(void)(((((u_arg_start)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}



(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
if (((((u_done) == (0LL))) || (((u_argc > 64LL))))) {
(void)(((((u_scan_argc)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
(void)(((((u_scan_argc)))) = ((((u_argc)))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_call(int64_t u_idx) {
    (void)u_idx;
int64_t u_start = 0;
int64_t u_argc = 0;
int64_t u_base = 0;
int64_t u_i = 0;
int64_t u_tid = 0;
int64_t u_entry_top = 0;
int64_t u_ty = 0;
int64_t u_expr_base = 0;
int64_t u_expr_len = 0;
int64_t u_expr_name = 0;
int64_t u_expr_end = 0;
(void)(((((u_start)))) = ((((u_tpos)))));
(void)(((((u_scan_call(((((u_start))))))))));
(void)(((((u_argc)))) = ((((u_scan_argc)))));
if (((((u_argc < 2LL))) || (((u_scan_any) == (0LL))))) {
return ((((u_emit_call_body(((((u_idx)))))))));
}
(void)(((((u_base)))) = ((((u_arg_sp)))));
if (((((alir_addsub(u_base, (int64_t)0, u_argc) > 8192LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
(void)(((((u_arg_sp)))) = ((((alir_addsub(u_base, (int64_t)0, u_argc))))));
(void)(((((u_tid)))) = ((((u_seq_id)))));
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
if ((((({ int64_t alir_c109_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c109_1 = (0LL); (alir_c109_0  >= alir_c109_1); }))))) {
(void)(((((u_rng_clear())))));
(void)(((((u_lp_count)))) = ((((0LL)))));
}
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_argc))))) {
(void)(((((u_arg_spos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))])))) = ((((u_scan_s[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))])))));
(void)(((((u_arg_epos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))])))) = ((((u_scan_e[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))])))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ ")))))))))));
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_argc))))) {
(void)(((((u_tpos)))) = ((((u_arg_spos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))])))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_expr())))));
(void)(((((u_cap_pop())))));
(void)(((((u_ty)))) = ((((u_last_type)))));
(void)(((((u_expr_base)))) = ((((u_cap_last_base)))));
(void)(((((u_expr_len)))) = ((((u_cap_last_len)))));
(void)(((((u_expr_name)))) = ((((u_last_expr_name)))));
(void)(((((u_expr_end)))) = ((((u_tpos)))));
if (((({ int64_t alir_e110_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e110_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e110_r = (alir_e110_0  == alir_e110_1); alir_e110_r; })))) {
(void)(((((u_emit_c_type(((((u_ty))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" alir_q")))))))))));
(void)(((((u_outnum(((((u_tid))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
(void)(((((u_outnum(((((u_i))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
(void)(((((u_cap_emit(((((u_expr_base)))), ((((u_expr_len))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"; ")))))))))));
}
(void)(((((u_arg_base[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_base)/sizeof(u_arg_base[0])))])))) = ((((u_expr_base)))));
(void)(((((u_arg_len[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_len)/sizeof(u_arg_len[0])))])))) = ((((u_expr_len)))));
(void)(((((u_arg_ty[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))])))) = ((((u_ty)))));
(void)(((((u_arg_name[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_name)/sizeof(u_arg_name[0])))])))) = ((((u_expr_name)))));
(void)(((((u_arg_epos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))])))) = ((((u_expr_end)))));
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_replay_base)))) = ((((u_base)))));
(void)(((((u_replay_count)))) = ((((u_argc)))));
(void)(((((u_replay_id)))) = ((((u_tid)))));
(void)(((((u_replay_active)))) = ((((1LL)))));
(void)(((((u_tpos)))) = ((((u_start)))));
(void)(((((u_emit_call_body(((((u_idx))))))))));
(void)(((((u_replay_active)))) = ((((0LL)))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
(void)(((((u_arg_sp)))) = ((((u_base)))));
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_call_body(int64_t u_idx) {
    (void)u_idx;
int64_t u_arr_name = 0;
int64_t u_slot = 0;
int64_t u_argn = 0;
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"printf(\"%lld\\n\", (long long)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"cetak expects int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak_teks"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"printf(\"%s\\n\", alir_teks_check((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"cetak_teks expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"cetak_teks\"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_teks"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"fputs(alir_teks_check((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"tulis_teks expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"tulis_teks\"), stdout)")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"fputs(alir_teks_check((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"tulis_galat expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"tulis_galat\"), stderr)")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat_int"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"fprintf(stderr, \"%lld\", (long long)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_galat_int expects int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_byte"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_tulis_byte((int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_byte expects int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"panjang"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_panjang((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"panjang expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"byte_teks"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_byte_teks((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"byte_teks expects teks\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"byte_teks index must be int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_eq"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_eq expects teks\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_eq expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((4LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"keluar"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_keluar((int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"keluar expects int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alokasi_teks"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_alokasi_teks((int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"alokasi_teks expects int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((2LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_salin"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_salin((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_salin expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((2LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_gabung"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_gabung((const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_gabung expects teks\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_gabung expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((2LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas_teks"))))))))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas_teks needs a text variable\n")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_bebas_teks(&(")))))))))));
(void)(((((u_emit_expr())))));
if (((((u_last_expr_name < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas_teks needs a text variable\n")))))))))));
}
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"bebas_teks expects teks\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alok"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_alok((int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"alok expects int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((5LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas"))))))))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas needs a pointer variable\n")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_bebas(&(")))))))))));
(void)(((((u_emit_expr())))));
if (((((u_last_expr_name < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas needs a pointer variable\n")))))))))));
}
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"bebas expects ptr\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_set"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ptr_set(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"ptr_set expects ptr\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_set offset must be int\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_set value must be int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_baru"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_baru(")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
(void)(((((u_last_type)))) = ((((6LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_panjang"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_panjang(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_panjang expects daftar_int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ambil"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_ambil(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_ambil expects daftar_int\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ambil index must be int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_dorong"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_dorong(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_dorong expects daftar_int\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_dorong value must be int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ubah"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_ubah(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_ubah expects daftar_int\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ubah index must be int\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ubah value must be int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_bebas"))))))))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"daftar_bebas needs a daftar_int variable\n")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_bebas(&(")))))))))));
(void)(((((u_emit_expr())))));
if (((((u_last_expr_name < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"daftar_bebas needs a daftar_int variable\n")))))))))));
}
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_bebas expects daftar_int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_byte"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ptr_byte(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"ptr_byte expects ptr\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_byte offset must be int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_dari_arr"))))))))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_dari_arr(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_array(((((((int64_t)(intptr_t)"teks_dari_arr needs an array variable\n")))))))))));
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
if (((((u_arr_name < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"teks_dari_arr needs an array name\n")))))))))));
}
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"teks_dari_arr start must be int\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"teks_dari_arr length must be int\n")))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
(void)(((((u_outtok(((((u_arr_name))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
(void)(((((u_outtok(((((u_arr_name))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0])))")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_last_type)))) = ((((2LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"argc"))))))))))) {
(void)(((((u_uses_arg)))) = ((((1LL)))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_argc")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"arg"))))))))))) {
(void)(((((u_uses_arg)))) = ((((1LL)))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_arg((int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arg expects int\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
(void)(((((u_last_type)))) = ((((2LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"baca_file"))))))))))) {
(void)(((((u_uses_baca)))) = ((((1LL)))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_baca_file(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"baca_file path must be teks\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_array(((((((int64_t)(intptr_t)"baca_file needs an array variable\n")))))))))));
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
if (((((u_arr_name < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"baca_file needs an array name\n")))))))))));
}
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"baca_file capacity must be int\n")))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
(void)(((((u_outtok(((((u_arr_name))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
(void)(((((u_outtok(((((u_arr_name))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0]))")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
if (((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_arr"))))))))))) {
(void)(((((u_uses_tulis)))) = ((((1LL)))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_tulis_arr(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_array(((((((int64_t)(intptr_t)"tulis_arr needs an array variable\n")))))))))));
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
if (((((u_arr_name < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"tulis_arr needs an array name\n")))))))))));
}
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_arr start must be int\n")))))))))));
(void)(((((u_expect(((((24LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_arr length must be int\n")))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
(void)(((((u_outtok(((((u_arr_name))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
(void)(((((u_outtok(((((u_arr_name))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0]))")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
return ((((0LL))));
}
(void)(((((u_slot)))) = ((((u_fn_slot(((((u_idx))))))))));
if (((((u_slot < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown function\n")))))))))));
}
(void)(((((u_rng_clear())))));
(void)(((((u_lp_count)))) = ((((0LL)))));
if (((((u_fn_ext[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ext)/sizeof(u_fn_ext[0])))]) == (1LL))))) {
if (((((u_fn_ret[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))]) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(int32_t)")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ext_")))))))))));
}
(void)(((((u_outtok(((((u_idx))))))))));
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_argn)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL))))) {
(void)(((((u_emit_expr())))));
if (((((u_argn >= u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))]))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arguments\n")))))))))));
}
if (((((u_last_type) != (u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_slot, (int64_t)0, 16LL), (int64_t)0, u_argn)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))]))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"argument type mismatch\n")))))))))));
}
(void)(((((u_argn)))) = ((((alir_addsub(u_argn, (int64_t)0, 1LL))))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_emit_expr())))));
if (((((u_argn >= u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))]))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arguments\n")))))))))));
}
if (((((u_last_type) != (u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_slot, (int64_t)0, 16LL), (int64_t)0, u_argn)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))]))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"argument type mismatch\n")))))))))));
}
(void)(((((u_argn)))) = ((((alir_addsub(u_argn, (int64_t)0, 1LL))))));
}
}
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outc(((((41LL))))))))));
if (((((u_argn) != (u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))]))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"wrong number of arguments\n")))))))))));
}
(void)(((((u_last_type)))) = ((((u_fn_ret[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))])))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_primary(void) {
int64_t u_k = 0;
int64_t u_idx = 0;
int64_t u_ty = 0;
int64_t u_eid = 0;
int64_t u_vslot = 0;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_k) == (1LL))))) {
if (((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
}
(void)(((((u_outn(((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
(void)(((((u_advance())))));
return ((((0LL))));
}
if (((((u_k) == (2LL))))) {
(void)(((((u_emit_string_at(((((u_tpos))))))))));
(void)(((((u_last_type)))) = ((((2LL)))));
(void)(((((u_advance())))));
return ((((0LL))));
}
if (((((u_k) == (38LL))) || (((u_k) == (39LL))))) {
if (((((u_k) == (38LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"1")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"0")))))))))));
}
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_advance())))));
return ((((0LL))));
}
if (((((u_k) == (3LL))))) {
(void)(((((u_idx)))) = ((((u_tpos)))));
(void)(((((u_last_expr_name)))) = ((((u_idx)))));
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL))))) {
(void)(((((u_advance())))));
(void)(((((u_emit_call(((((u_idx))))))))));
(void)(((((u_rng_clear())))));
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
return ((((0LL))));
}
(void)(((((u_ty)))) = ((((u_lookup_sym(((((u_idx))))))))));
if (((((u_ty) == (0LL))))) {
(void)(((((u_eid)))) = ((((u_variant_enum(((((u_idx))))))))));
if (((((u_eid < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown variable\n")))))))))));
}
(void)(((((u_vslot)))) = ((((u_enum_variant_slot(((((u_eid)))), ((((u_idx))))))))));
(void)(((((u_outn(((((alir_addsub(u_vslot, (int64_t)1, alir_muldivmod(u_eid, (int64_t)0, 32LL))))))))))));
(void)(((((u_last_type)))) = ((((alir_addsub(200LL, (int64_t)0, u_eid))))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
return ((((0LL))));
}
if (((((u_ty) == (1LL))))) {
(void)(((((u_last_plain_name)))) = ((((u_idx)))));
}
(void)(((((u_last_type)))) = ((((u_ty)))));
(void)(((((u_last_lvalue)))) = ((((1LL)))));
(void)(((((u_outtok(((((u_idx))))))))));
return ((((0LL))));
}
if (((((u_k) == (18LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outc(((((41LL))))))))));
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected expression\n")))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_postfix(void) {
int64_t u_name_idx = 0;
int64_t u_base_ty = 0;
int64_t u_base_lv = 0;
int64_t u_field_idx = 0;
int64_t u_fslot = 0;
(void)(((((u_emit_primary())))));
(void)(((((u_name_idx)))) = ((((u_last_expr_name)))));
(void)(((((u_base_ty)))) = ((((u_last_type)))));
(void)(((((u_base_lv)))) = ((((u_last_lvalue)))));
while (((((1LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL))))) {
if (((((u_name_idx < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"only a variable can be indexed\n")))))))))));
}
if (((({ int64_t alir_e111_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_base_ty))))))); int64_t alir_e111_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e111_r = (alir_e111_0  == alir_e111_1); alir_e111_r; })))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"only an array can be indexed\n")))))))))));
}
(void)(((((u_advance())))));
(void)(((((({ int64_t alir_q112_0 = ((((u_name_idx)))); int64_t alir_q112_1 = ((((u_array_size_of(((((u_name_idx))))))))); u_check_static_index(alir_q112_0, alir_q112_1); }))))));
if (((((u_cc_index_hit) == (1LL))))) {
(void)(((((u_cap_push())))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
(void)(((((u_expect(((((23LL))))))))));
(void)(((((u_cap_pop())))));
(void)(((((u_outc(((((91LL))))))))));
(void)(((((u_outnum(((((u_cc_index_val))))))))));
(void)(((((u_outc(((((93LL))))))))));
} else if (((((u_fast_mode) == (1LL))))) {
(void)(((((u_outc(((((91LL))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
(void)(((((u_expect(((((23LL))))))))));
(void)(((((u_outc(((((93LL))))))))));
} else if (((({ int64_t alir_e114_0 = (int64_t)(intptr_t)((({ int64_t alir_q113_0 = ((((u_tpos)))); int64_t alir_q113_1 = ((((u_array_size_of(((((u_name_idx))))))))); u_iv_safe(alir_q113_0, alir_q113_1); }))); int64_t alir_e114_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e114_r = (alir_e114_0  == alir_e114_1); alir_e114_r; })))) {
(void)(((((u_outc(((((91LL))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
(void)(((((u_expect(((((23LL))))))))));
(void)(((((u_outc(((((93LL))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"[alir_idx((int64_t)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
(void)(((((u_expect(((((23LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(sizeof(")))))))))));
(void)(((((u_outtok(((((u_name_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
(void)(((((u_outtok(((((u_name_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0])))]")))))))))));
}


(void)(((((u_base_ty)))) = ((((u_array_element_type(((((u_base_ty))))))))));
(void)(((((u_last_type)))) = ((((u_base_ty)))));
(void)(((((u_last_expr_name)))) = ((((u_name_idx)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_last_lvalue)))) = ((((1LL)))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (41LL))))) {
(void)(((((u_advance())))));
(void)(((((u_field_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
if (((((u_base_ty < 100LL))) || (((u_base_ty >= 200LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"field access needs a struct value\n")))))))))));
}
(void)(((((u_fslot)))) = ((((u_struct_field_slot(((((alir_addsub(u_base_ty, (int64_t)1, 100LL))))), ((((u_field_idx))))))))));
if (((((u_fslot < 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct has no such field\n")))))))))));
}
(void)(((((u_outc(((((46LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_f_")))))))))));
(void)(((((u_outraw(((((u_field_idx))))))))));
(void)(((((u_base_ty)))) = ((((u_st_field_ty[alir_idx((int64_t)(((((u_fslot))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))])))));
(void)(((((u_last_type)))) = ((((u_base_ty)))));
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
if (((((u_base_lv) == (0LL))))) {
(void)(((((u_last_lvalue)))) = ((((0LL)))));
} else {
(void)(((((u_last_lvalue)))) = ((((2LL)))));
}
(void)(((((u_base_lv)))) = ((((u_last_lvalue)))));
(void)(((((u_name_idx)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
return ((((0LL))));
}

}
return ((((0LL))));
    return 0;
}

int64_t u_emit_unary(void) {
int64_t u_k = 0;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_k) == (5LL))) || (((u_k) == (17LL))))) {
(void)(((((u_advance())))));
if (((((u_k) == (5LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)) && ((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"(-9223372036854775807LL - 1LL)")))))))))));
} else if (((((u_fast_mode) == (1LL))))) {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_outc(((((45LL))))))))));
(void)(((((u_emit_unary())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"unary operator expects int\n")))))))))));
(void)(((((u_outc(((((41LL))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_neg(")))))))))));
(void)(((((u_emit_unary())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"unary operator expects int\n")))))))))));
(void)(((((u_outc(((((41LL))))))))));
}

(void)(((((u_last_type)))) = ((((1LL)))));
} else {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_outc(((((33LL))))))))));
(void)(((((u_emit_unary())))));
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical not expects bool\n")))))))))));
(void)(((((u_outc(((((41LL))))))))));
(void)(((((u_last_type)))) = ((((4LL)))));
}
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
(void)(((((u_emit_postfix())))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_mul(void) {
int64_t u_count = 0;
int64_t u_op = 0;
int64_t u_k = 0;
int64_t u_level = 0;
int64_t u_op_start = 0;
int64_t u_any_call = 0;
(void)(((((u_level)))) = ((((u_cap_depth)))));
(void)(((((u_count)))) = ((((0LL)))));
(void)(((((u_op_start)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_unary())))));
(void)(((((u_cap_pop())))));
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (6LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (7LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (8LL))))) {
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
(void)(((((u_op)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (7LL))))) {
(void)(((((u_op)))) = ((((1LL)))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (8LL))))) {
(void)(((((u_op)))) = ((((2LL)))));
}

(void)(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))) = ((((u_op)))));
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
if (((((u_count >= 127LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too complex\n")))))))))));
}
(void)(((((u_advance())))));
(void)(((((u_op_start)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_unary())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
(void)(((((u_cap_pop())))));
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
}
if (((((u_count) == (0LL))))) {
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
return ((((0LL))));
}
(void)(((((u_any_call)))) = ((((0LL)))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k <= u_count))))) {
if (((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]) == (1LL))))) {
(void)(((((u_any_call)))) = ((((1LL)))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((u_any_call) == (1LL))))) {
(void)(((((u_emit_arith_seq(((((u_level)))), ((((u_count)))), ((((1LL))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
if (((((u_fast_mode) == (1LL))))) {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_count))))) {
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
if (((((u_op) == (0LL))))) {
(void)(((((u_outc(((((42LL))))))))));
} else if (((((u_op) == (1LL))))) {
(void)(((((u_outc(((((47LL))))))))));
} else {
(void)(((((u_outc(((((37LL))))))))));
}

(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_outc(((((41LL))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_count))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_muldivmod(")))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_count))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
(void)(((((u_outnum(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_last_type)))) = ((((1LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_add(void) {
int64_t u_count = 0;
int64_t u_op = 0;
int64_t u_k = 0;
int64_t u_level = 0;
int64_t u_op_start = 0;
int64_t u_any_call = 0;
(void)(((((u_level)))) = ((((u_cap_depth)))));
(void)(((((u_count)))) = ((((0LL)))));
(void)(((((u_op_start)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_mul())))));
(void)(((((u_cap_pop())))));
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (4LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL))))) {
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
(void)(((((u_op)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL))))) {
(void)(((((u_op)))) = ((((1LL)))));
}
(void)(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))) = ((((u_op)))));
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
if (((((u_count >= 127LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too complex\n")))))))))));
}
(void)(((((u_advance())))));
(void)(((((u_op_start)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_mul())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
(void)(((((u_cap_pop())))));
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
}
if (((((u_count) == (0LL))))) {
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
return ((((0LL))));
}
(void)(((((u_any_call)))) = ((((0LL)))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k <= u_count))))) {
if (((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]) == (1LL))))) {
(void)(((((u_any_call)))) = ((((1LL)))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
if (((((u_any_call) == (1LL))))) {
(void)(((((u_emit_arith_seq(((((u_level)))), ((((u_count)))), ((((0LL))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
if (((((u_fast_mode) == (1LL))))) {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_count))))) {
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
if (((((u_op) == (0LL))))) {
(void)(((((u_outc(((((43LL))))))))));
} else {
(void)(((((u_outc(((((45LL))))))))));
}
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_outc(((((41LL))))))))));
(void)(((((u_last_type)))) = ((((1LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_count))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_addsub(")))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_count))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
(void)(((((u_outnum(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_last_type)))) = ((((1LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_rel(void) {
int64_t u_had = 0;
int64_t u_op = 0;
int64_t u_start = 0;
int64_t u_lend = 0;
int64_t u_rstart = 0;
int64_t u_rend = 0;
int64_t u_lbase = 0;
int64_t u_llen = 0;
int64_t u_rbase = 0;
int64_t u_rlen = 0;
int64_t u_lcall = 0;
int64_t u_rcall = 0;
int64_t u_id = 0;
int64_t u_entry_top = 0;
(void)(((((u_had)))) = ((((0LL)))));
if (((({ int64_t alir_e115_0 = (int64_t)(intptr_t)((u_expr_has_call_here())); int64_t alir_e115_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e115_r = (alir_e115_0  == alir_e115_1); alir_e115_r; })))) {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_emit_add())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL))))) {
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
(void)(((((u_had)))) = ((((1LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


(void)(((((u_emit_add())))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
}
}
(void)(((((u_outc(((((41LL))))))))));
if (((((u_had) == (1LL))))) {
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
return ((((0LL))));
}
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
(void)(((((u_start)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_add())))));
(void)(((((u_cap_pop())))));
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
(void)(((((u_lend)))) = ((((u_tpos)))));
(void)(((((u_lcall)))) = ((((u_span_has_call(((((u_start)))), ((((u_lend))))))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL))))) {
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
(void)(((((u_had)))) = ((((1LL)))));
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
(void)(((((u_advance())))));
(void)(((((u_rstart)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_add())))));
(void)(((((u_cap_pop())))));
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
(void)(((((u_rend)))) = ((((u_tpos)))));
(void)(((((u_rcall)))) = ((((u_span_has_call(((((u_rstart)))), ((((u_rend))))))))));
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
}
if (((((u_lcall) == (1LL))) || (((u_rcall) == (1LL))))) {
(void)(((((u_id)))) = ((((u_seq_id)))));
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_c")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (")))))))))));
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); int64_t alir_c")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1 = (")))))))))));
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); (alir_c")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 ")))))))))));
if (((((u_op) == (9LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if (((((u_op) == (10LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if (((((u_op) == (11LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_c")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1); })")))))))))));
} else {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
if (((((u_op) == (9LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if (((((u_op) == (10LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if (((((u_op) == (11LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
(void)(((((u_outc(((((41LL))))))))));
}
} else {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
(void)(((((u_outc(((((41LL))))))))));
}
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
if (((((u_had) == (1LL))))) {
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_eq(void) {
int64_t u_had = 0;
int64_t u_cur = 0;
int64_t u_start = 0;
int64_t u_rstart = 0;
int64_t u_neg = 0;
int64_t u_id = 0;
int64_t u_ty = 0;
int64_t u_count = 0;
int64_t u_entry_top = 0;
int64_t u_lbase = 0;
int64_t u_llen = 0;
int64_t u_rbase = 0;
int64_t u_rlen = 0;
if (((({ int64_t alir_e116_0 = (int64_t)(intptr_t)((u_expr_has_call_here())); int64_t alir_e116_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e116_r = (alir_e116_0  == alir_e116_1); alir_e116_r; })))) {
(void)(((((u_had)))) = ((((0LL)))));
(void)(((((u_neg)))) = ((((0LL)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_rel())))));
(void)(((((u_cap_pop())))));
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
(void)(((((u_cur)))) = ((((u_last_type)))));
if (((((u_cur) == (2LL)) && (((((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)(")))))))))));
} else {
(void)(((((u_advance())))));
(void)(((((u_neg)))) = ((((1LL)))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"!(alir_teks_eq((const char *)(intptr_t)(")))))))))));
}
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
(void)(((((u_emit_rel())))));
if (((((u_last_type) != (2LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
if (((((u_neg) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)")))")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
}
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))) {
if (((((u_had) == (0LL))))) {
if (((((u_cur) != (1LL)) && ((u_cur) != (4LL)) && ((u_cur) != (5LL)) && ((u_cur) != (6LL)) && ((u_cur < 200LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality expects int, bool, ptr, or enum\n")))))))))));
}
}
(void)(((((u_had)))) = ((((1LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
} else {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
}
(void)(((((u_emit_rel())))));
if (((((u_last_type) != (u_cur))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
(void)(((((u_cur)))) = ((((4LL)))));
}
(void)(((((u_outc(((((41LL))))))))));
if (((((u_had) == (1LL))))) {
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
return ((((0LL))));
}
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
(void)(((((u_start)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_rel())))));
(void)(((((u_cap_pop())))));
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
(void)(((((u_cur)))) = ((((u_last_type)))));
if (((((u_cur) == (2LL)) && (((((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))))))) {
(void)(((((u_neg)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))) {
(void)(((((u_neg)))) = ((((1LL)))));
}
(void)(((((u_advance())))));
(void)(((((u_rstart)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_rel())))));
(void)(((((u_cap_pop())))));
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
if (((((u_last_type) != (2LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
(void)(((((u_id)))) = ((((u_seq_id)))));
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (int64_t)(intptr_t)(")))))))))));
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); int64_t alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1 = (int64_t)(intptr_t)(")))))))))));
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
if (((((u_neg) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"!(")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0, (const char *)(intptr_t)alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1)")))))))))));
if (((((u_neg) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (13LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (14LL))))) {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
(void)(((((u_outc(((((41LL))))))))));
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
return ((((0LL))));
}
(void)(((((u_had)))) = ((((0LL)))));
(void)(((((u_id)))) = ((((u_seq_id)))));
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (int64_t)(intptr_t)(")))))))))));
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
(void)(((((u_count)))) = ((((0LL)))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))) {
if (((((u_had) == (0LL))))) {
if (((((u_cur) != (1LL)) && ((u_cur) != (4LL)) && ((u_cur) != (5LL)) && ((u_cur) != (6LL)) && ((u_cur < 200LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality expects int, bool, ptr, or enum\n")))))))))));
}
}
(void)(((((u_had)))) = ((((1LL)))));
(void)(((((u_neg)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))) {
(void)(((((u_neg)))) = ((((1LL)))));
}
(void)(((((u_advance())))));
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
(void)(((((u_rstart)))) = ((((u_tpos)))));
(void)(((((u_cap_push())))));
(void)(((((u_emit_rel())))));
(void)(((((u_cap_pop())))));
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
(void)(((((u_ty)))) = ((((u_last_type)))));
if (((((u_ty) != (u_cur))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
(void)(((((u_outnum(((((alir_addsub(u_count, (int64_t)0, 1LL)))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (int64_t)(intptr_t)(")))))))))));
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
if (((((u_count) == (0LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r = (alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 ")))))))))));
if (((((u_neg) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1); ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r = (alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r ")))))))))));
if (((((u_neg) == (1LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
(void)(((((u_outnum(((((alir_addsub(u_count, (int64_t)0, 1LL)))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
}
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
(void)(((((u_cur)))) = ((((4LL)))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
(void)(((((u_outnum(((((u_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r; })")))))))))));
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_and(void) {
int64_t u_had = 0;
(void)(((((u_had)))) = ((((0LL)))));
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_emit_eq())))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL))))) {
if (((((u_had) == (0LL))))) {
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
(void)(((((u_had)))) = ((((1LL)))));
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" && ")))))))))));
(void)(((((u_emit_eq())))));
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
(void)(((((u_outc(((((41LL))))))))));
if (((((u_had) == (1LL))))) {
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_or(void) {
int64_t u_had = 0;
(void)(((((u_had)))) = ((((0LL)))));
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_emit_and())))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (16LL))))) {
if (((((u_had) == (0LL))))) {
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
(void)(((((u_had)))) = ((((1LL)))));
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" || ")))))))))));
(void)(((((u_emit_and())))));
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
(void)(((((u_outc(((((41LL))))))))));
if (((((u_had) == (1LL))))) {
(void)(((((u_last_type)))) = ((((4LL)))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_expr(void) {
int64_t u_i = 0;
int64_t u_idx = 0;
int64_t u_matched = 0;
if (((((u_replay_active) == (1LL))))) {
(void)(((((u_i)))) = ((((0LL)))));
(void)(((((u_matched)))) = ((((0LL)))));
while (((((u_i < u_replay_count)) && ((u_matched) == (0LL))))) {
(void)(((((u_idx)))) = ((((alir_addsub(u_replay_base, (int64_t)0, u_i))))));
if (((((u_tpos) == (u_arg_spos[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))]))))) {
(void)(((((u_matched)))) = ((((1LL)))));
if (((({ int64_t alir_e117_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_arg_ty[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))]))))))); int64_t alir_e117_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e117_r = (alir_e117_0  == alir_e117_1); alir_e117_r; })))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_q")))))))))));
(void)(((((u_outnum(((((u_replay_id))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
(void)(((((u_outnum(((((u_i))))))))));
(void)(((((u_last_type)))) = ((((u_arg_ty[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))])))));
(void)(((((u_last_lvalue)))) = ((((0LL)))));
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
(void)(((((u_last_expr_name)))) = ((((u_arg_name[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_name)/sizeof(u_arg_name[0])))])))));
(void)(((((u_tpos)))) = ((((u_arg_epos[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))])))));
return ((((0LL))));
}
} else {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
}
if (((((u_matched) == (0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"internal error: call replay mismatch\n")))))))))));
}
}
if (((((u_expr_depth >= 256LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
(void)(((((u_expr_depth)))) = ((((alir_addsub(u_expr_depth, (int64_t)0, 1LL))))));
(void)(((((u_emit_or())))));
(void)(((((u_expr_depth)))) = ((((alir_addsub(u_expr_depth, (int64_t)1, 1LL))))));
if (((((u_cap_depth) == (0LL))))) {
(void)(((((u_cap_top)))) = ((((0LL)))));
}
return ((((0LL))));
    return 0;
}

int64_t u_counter_step(void) {
int64_t u_k = 0;
int64_t u_s = 0;
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))))) {
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (4LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (5LL))))) {
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))) || (((u_tval[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]) != (1LL))) || (((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))))) {
return ((((0LL))));
}
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL))))) {
return ((((0LL))));
}
(void)(((((u_s)))) = ((((u_rng_slot(((((u_tpos))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
while (((((u_k >= 0LL))))) {
if (((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]) == (1LL)) && ((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s))))) {
if (((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (4LL))))) {
if (((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (1LL))))) {
return ((((0LL))));
}
if (((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL)) && ((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))]) == (9223372036854775807LL))))) {
return ((((0LL))));
}
return ((((1LL))));
}
if (((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (0LL))))) {
return ((((0LL))));
}
return ((((1LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_emit_stmt(void) {
int64_t u_k = 0;
int64_t u_lhs_type = 0;
int64_t u_lhs_tok = 0;
int64_t u_rhs_start = 0;
int64_t u_plain_lhs = 0;
int64_t u_step = 0;
int64_t u_saved_fast = 0;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
if (((((u_k) == (30LL))))) {
(void)(((((u_emit_state_decl(((((0LL))))))))));
return ((((0LL))));
}
if (((((u_k) == (32LL))))) {
(void)(((((u_emit_if())))));
return ((((0LL))));
}
if (((((u_k) == (34LL))))) {
(void)(((((u_emit_while())))));
return ((((0LL))));
}
if (((((u_k) == (35LL))))) {
(void)(((((u_advance())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"return ")))))))))));
(void)(((((u_emit_expr())))));
if (((((u_last_type) != (u_cur_ret))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"return type mismatch\n")))))))))));
}
(void)(((((u_expect(((((25LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
return ((((0LL))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"(void)(")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_lhs_type)))) = ((((u_last_type)))));
(void)(((((u_plain_lhs)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL))))) {
if (((((u_last_plain_name >= 0LL)) && ((u_lhs_type) == (1LL)) && ({ int64_t alir_e118_0 = (int64_t)(intptr_t)((u_lookup_sym(((((u_last_plain_name))))))); int64_t alir_e118_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e118_r = (alir_e118_0  == alir_e118_1); alir_e118_r; })))) {
(void)(((((u_plain_lhs)))) = ((((1LL)))));
(void)(((((u_lhs_tok)))) = ((((u_last_plain_name)))));
}
(void)(((((u_advance())))));
if (((((u_last_lvalue) == (0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"invalid assignment target\n")))))))))));
}
if (((({ int64_t alir_e119_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_lhs_type))))))); int64_t alir_e119_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e119_r = (alir_e119_0  == alir_e119_1); alir_e119_r; })))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"cannot assign to an array\n")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
(void)(((((u_rhs_start)))) = ((((u_tpos)))));
(void)(((((u_step)))) = ((((0LL)))));
if (((((u_plain_lhs) == (1LL))))) {
(void)(((((u_step)))) = ((((u_counter_step())))));
}
if (((((u_step) == (1LL))))) {
(void)(((((u_saved_fast)))) = ((((u_fast_mode)))));
(void)(((((u_fast_mode)))) = ((((1LL)))));
(void)(((((u_emit_expr())))));
(void)(((((u_fast_mode)))) = ((((u_saved_fast)))));
} else {
(void)(((((u_emit_expr())))));
}
if (((((u_last_type) != (u_lhs_type))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"assignment type mismatch\n")))))))))));
}
if (((((u_plain_lhs) == (1LL))))) {
if (((({ int64_t alir_e120_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_rhs_start)))), ((((25LL))))))); int64_t alir_e120_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e120_r = (alir_e120_0  == alir_e120_1); alir_e120_r; })))) {
(void)(((((u_rng_set(((((u_lhs_tok)))), ((((u_rng_last))))))))));
} else {
(void)(((((u_rng_unset(((((u_lhs_tok))))))))));
}
(void)(((((u_lp_drop(((((u_lhs_tok))))))))));
}
}
(void)(((((u_expect(((((25LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)");\n")))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_block_body(void) {
(void)(((((u_expect(((((20LL))))))))));
(void)(((((u_enter_scope())))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL))))) {
(void)(((((u_emit_stmt())))));
}
(void)(((((u_expect(((((21LL))))))))));
(void)(((((u_leave_scope())))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_if(void) {
int64_t u_is_const = 0;
int64_t u_cval = 0;
int64_t u_p = 0;
(void)(((((u_advance())))));
(void)(((((u_expect(((((18LL))))))))));
(void)(((((u_is_const)))) = ((((0LL)))));
(void)(((((u_cval)))) = ((((0LL)))));
(void)(((((u_cc_ok)))) = ((((1LL)))));
(void)(((((u_p)))) = ((((u_cc_expr(((((u_tpos))))))))));
if (((((u_cc_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL))))) {
(void)(((((u_is_const)))) = ((((1LL)))));
(void)(((((u_cval)))) = ((((u_cc_val)))));
}
if (((((u_is_const) == (1LL))))) {
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"if condition must be int or bool\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
if (((((u_cval) != (0LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"{\n")))))))))));
(void)(((((u_emit_block_body())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL))))) {
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL))))) {
(void)(((((u_emit_if())))));
} else {
(void)(((((u_emit_block_body())))));
}
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
}
} else {
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
(void)(((((u_emit_block_body())))));
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
(void)(((((u_rng_clear())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL))))) {
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL))))) {
(void)(((((u_emit_if())))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"{\n")))))))))));
(void)(((((u_emit_block_body())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
}
}
}
(void)(((((u_rng_clear())))));
return ((((0LL))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"if (")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"if condition must be int or bool\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)") {\n")))))))))));
(void)(((((u_emit_block_body())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"}")))))))))));
(void)(((((u_rng_clear())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL))))) {
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" else ")))))))))));
(void)(((((u_emit_if())))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" else {\n")))))))))));
(void)(((((u_emit_block_body())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"}")))))))))));
}
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"\n")))))))))));
(void)(((((u_rng_clear())))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_while(void) {
int64_t u_pushed = 0;
int64_t u_guarded = 0;
(void)(((((u_pushed)))) = ((((u_lp_enter())))));
(void)(((((u_guarded)))) = ((((u_lp_guard_push())))));
(void)(((((u_rng_clear())))));
(void)(((((u_advance())))));
(void)(((((u_expect(((((18LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"while (")))))))))));
(void)(((((u_emit_expr())))));
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"while condition must be int or bool\n")))))))))));
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)") {\n")))))))))));
if (((((u_guarded) == (1LL)) && ((u_lp_count > 0LL))))) {
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
}
(void)(((((u_rng_clear())))));
(void)(((((u_emit_block_body())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
if (((((u_pushed) == (1LL))))) {
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
}
(void)(((((u_rng_clear())))));
return ((((0LL))));
    return 0;
}

int64_t u_itgt_reset(void) {
(void)(((((u_itgt_len)))) = ((((0LL)))));
return ((((0LL))));
    return 0;
}

int64_t u_itgt_char(int64_t u_c) {
    (void)u_c;
if (((((u_itgt_len >= 8192LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer target too large\n")))))))))));
}
(void)(((((u_itgt[alir_idx((int64_t)(((((u_itgt_len))))), (int64_t)(sizeof(u_itgt)/sizeof(u_itgt[0])))])))) = ((((u_c)))));
(void)(((((u_itgt_len)))) = ((((alir_addsub(u_itgt_len, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_itgt_text(int64_t u_s) {
    (void)u_s;
int64_t u_k = 0;
int64_t u_len = 0;
int64_t u_c = 0;
(void)(((((u_k)))) = ((((0LL)))));
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
while (((((u_k < u_len))))) {
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
(void)(((((u_itgt_char(((((u_c))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_itgt_raw(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
(void)(((((u_itgt_char(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_itgt_tok(int64_t u_idx) {
    (void)u_idx;
(void)(((((u_itgt_char(((((117LL))))))))));
(void)(((((u_itgt_char(((((95LL))))))))));
(void)(((((u_itgt_raw(((((u_idx))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_itgt_num(int64_t u_value) {
    (void)u_value;
int64_t u_d[32LL] = {0};
int64_t u_cnt = 0;
(void)(((((u_cnt)))) = ((((0LL)))));
if (((((u_value) == (0LL))))) {
(void)(((((u_itgt_char(((((48LL))))))))));
return ((((0LL))));
}
while (((((u_value > 0LL))))) {
(void)(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
while (((((u_cnt > 0LL))))) {
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
(void)(((((u_itgt_char(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_itgt_emit(void) {
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_itgt_len))))) {
(void)(((((u_outc(((((u_itgt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_itgt)/sizeof(u_itgt[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_init_value(int64_t u_ty) {
    (void)u_ty;
int64_t u_sid = 0;
int64_t u_fields = 0;
int64_t u_k = 0;
int64_t u_saved = 0;
int64_t u_fslot = 0;
int64_t u_more = 0;
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
if (((((u_ty >= 100LL)) && ((u_ty < 200LL))))) {
(void)(((((u_sid)))) = ((((alir_addsub(u_ty, (int64_t)1, 100LL))))));
(void)(((((u_fields)))) = ((((u_st_field_n[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))));
(void)(((((u_expect(((((20LL))))))))));
(void)(((((u_k)))) = ((((0LL)))));
(void)(((((u_more)))) = ((((1LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
(void)(((((u_more)))) = ((((0LL)))));
}
while (((((u_more) == (1LL))))) {
if (((((u_k >= u_fields))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many initializers for struct\n")))))))))));
}
(void)(((((u_saved)))) = ((((u_itgt_len)))));
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)".alir_f_")))))))))));
(void)(((((u_itgt_raw(((((u_st_field_tok[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_sid, (int64_t)0, 32LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))]))))))))));
(void)(((((u_fslot)))) = ((((alir_addsub(alir_muldivmod(u_sid, (int64_t)0, 32LL), (int64_t)0, u_k))))));
(void)(((((u_init_value(((((u_st_field_ty[alir_idx((int64_t)(((((u_fslot))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))]))))))))));
(void)(((((u_itgt_len)))) = ((((u_saved)))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL))))) {
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
(void)(((((u_more)))) = ((((0LL)))));
}
}
(void)(((((u_expect(((((21LL))))))))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}
} else {
(void)(((((u_itgt_emit())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
(void)(((((u_emit_expr())))));
if (((((u_last_type) != (u_ty))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_init_array(int64_t u_ty, int64_t u_size) {
    (void)u_ty;
    (void)u_size;
int64_t u_k = 0;
int64_t u_saved = 0;
int64_t u_elem = 0;
int64_t u_more = 0;
(void)(((((u_elem)))) = ((((u_array_element_type(((((u_ty))))))))));
(void)(((((u_expect(((((20LL))))))))));
(void)(((((u_k)))) = ((((0LL)))));
(void)(((((u_more)))) = ((((1LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
(void)(((((u_more)))) = ((((0LL)))));
}
while (((((u_more) == (1LL))))) {
if (((((u_k >= u_size))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many initializers for array\n")))))))))));
}
(void)(((((u_saved)))) = ((((u_itgt_len)))));
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)"[")))))))))));
(void)(((((u_itgt_num(((((u_k))))))))));
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)"]")))))))))));
(void)(((((u_init_value(((((u_elem))))))))));
(void)(((((u_itgt_len)))) = ((((u_saved)))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL))))) {
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
(void)(((((u_more)))) = ((((0LL)))));
}
}
(void)(((((u_expect(((((21LL))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_state_decl(int64_t u_top) {
    (void)u_top;
int64_t u_name_idx = 0;
int64_t u_size_val = 0;
int64_t u_ty = 0;
int64_t u_base_ty = 0;
int64_t u_has_list = 0;
int64_t u_init_start = 0;
(void)(((((u_advance())))));
(void)(((((u_name_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
(void)(((((u_expect(((((26LL))))))))));
(void)(((((u_ty)))) = ((((u_parse_type())))));
(void)(((((u_base_ty)))) = ((((u_ty)))));
(void)(((((u_size_val)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL))))) {
if (((((u_base_ty) == (1LL))))) {
(void)(((((u_ty)))) = ((((3LL)))));
} else if (((((u_base_ty >= 100LL)) && ((u_base_ty < 200LL))))) {
(void)(((((u_ty)))) = ((((alir_addsub(200LL, (int64_t)0, u_base_ty))))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"arrays must hold int or struct\n")))))))))));
}

(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL))))) {
if (((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))) || (((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))] <= 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"array size must be positive\n")))))))))));
}
(void)(((((u_size_val)))) = ((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
(void)(((((u_advance())))));
if (((((u_top) == (0LL))))) {
if (((((u_arr_count >= 256LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arrays\n")))))))))));
}
(void)(((((u_arr_idx[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))])))) = ((((u_name_idx)))));
(void)(((((u_arr_size[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))])))) = ((((u_size_val)))));
(void)(((((u_arr_count)))) = ((((alir_addsub(u_arr_count, (int64_t)0, 1LL))))));
}
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected array size\n")))))))))));
}
(void)(((((u_expect(((((23LL))))))))));
}
(void)(((((u_has_list)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_has_list)))) = ((((1LL)))));
}
if (((((u_top) == (0LL))))) {
(void)(((((u_bind_sym(((((u_name_idx)))), ((((u_ty))))))))));
(void)(((((u_emit_c_type(((((u_ty))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
(void)(((((u_outtok(((((u_name_idx))))))))));
if (((({ int64_t alir_e121_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e121_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e121_r = (alir_e121_0  == alir_e121_1); alir_e121_r; })))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"[")))))))))));
(void)(((((u_outn(((((u_size_val))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"] = {0}")))))))))));
} else if (((((u_ty >= 100LL)) && ((u_ty < 200LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)" = {0}")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" = 0")))))))))));
}

(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL))))) {
if (((((u_top) == (1LL))))) {
(void)(((((u_last_name)))) = ((((u_name_idx)))));
return ((((1LL))));
}
(void)(((((u_advance())))));
(void)(((((u_init_start)))) = ((((u_tpos)))));
if (((((u_has_list) == (1LL))))) {
(void)(((((u_itgt_reset())))));
(void)(((((u_itgt_tok(((((u_name_idx))))))))));
if (((({ int64_t alir_e122_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e122_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e122_r = (alir_e122_0  == alir_e122_1); alir_e122_r; })))) {
(void)(((((u_init_array(((((u_ty)))), ((((u_size_val))))))))));
} else if (((((u_ty >= 100LL)) && ((u_ty < 200LL))))) {
(void)(((((u_init_value(((((u_ty))))))))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}

(void)(((((u_expect(((((25LL))))))))));
return ((((0LL))));
}
if (((({ int64_t alir_e123_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e123_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e123_r = (alir_e123_0  == alir_e123_1); alir_e123_r; })))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"array initializer must be a list\n")))))))))));
}
(void)(((((u_outtok(((((u_name_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
(void)(((((u_emit_expr())))));
if (((((u_last_type) != (u_ty))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
if (((((u_ty) == (1LL)) && ((u_name_idx >= 0LL))))) {
if (((({ int64_t alir_e124_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_init_start)))), ((((25LL))))))); int64_t alir_e124_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e124_r = (alir_e124_0  == alir_e124_1); alir_e124_r; })))) {
(void)(((((u_rng_set(((((u_name_idx)))), ((((u_rng_last))))))))));
} else {
(void)(((((u_rng_unset(((((u_name_idx))))))))));
}
}
(void)(((((u_expect(((((25LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
return ((((0LL))));
}
(void)(((((u_expect(((((25LL))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_emit_top_state(void) {
int64_t u_has_init = 0;
int64_t u_ty = 0;
int64_t u_init_start = 0;
(void)(((((u_target)))) = ((((0LL)))));
(void)(((((u_has_init)))) = ((((u_emit_state_decl(((((1LL))))))))));
if (((((u_has_init) == (1LL))))) {
(void)(((((u_ty)))) = ((((u_lookup_sym(((((u_last_name))))))))));
(void)(((((u_target)))) = ((((1LL)))));
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_itgt_reset())))));
(void)(((((u_itgt_tok(((((u_last_name))))))))));
if (((({ int64_t alir_e125_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e125_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e125_r = (alir_e125_0  == alir_e125_1); alir_e125_r; })))) {
(void)(((((({ int64_t alir_q126_0 = ((((u_ty)))); int64_t alir_q126_1 = ((((u_array_size_of(((((u_last_name))))))))); u_init_array(alir_q126_0, alir_q126_1); }))))));
} else if (((((u_ty >= 100LL)) && ((u_ty < 200LL))))) {
(void)(((((u_init_value(((((u_ty))))))))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}

(void)(((((u_expect(((((25LL))))))))));
return ((((0LL))));
}
if (((({ int64_t alir_e127_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e127_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e127_r = (alir_e127_0  == alir_e127_1); alir_e127_r; })))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"array initializer must be a list\n")))))))))));
}
(void)(((((u_outtok(((((u_last_name))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
(void)(((((u_init_start)))) = ((((u_tpos)))));
(void)(((((u_emit_expr())))));
if (((((u_last_type) != (u_ty))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
if (((((u_ty) == (1LL)) && ((u_last_name >= 0LL))))) {
if (((({ int64_t alir_e128_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_init_start)))), ((((25LL))))))); int64_t alir_e128_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e128_r = (alir_e128_0  == alir_e128_1); alir_e128_r; })))) {
(void)(((((u_rng_set(((((u_last_name)))), ((((u_rng_last))))))))));
} else {
(void)(((((u_rng_unset(((((u_last_name))))))))));
}
}
(void)(((((u_expect(((((25LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_parse_signature(int64_t u_mode) {
    (void)u_mode;
int64_t u_name_idx = 0;
int64_t u_p_idx = 0;
int64_t u_ty = 0;
int64_t u_k = 0;
(void)(((((u_advance())))));
(void)(((((u_name_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
(void)(((((u_expect(((((18LL))))))))));
(void)(((((u_param_count)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL))))) {
(void)(((((u_more)))) = ((((1LL)))));
while (((((u_more) == (1LL))))) {
if (((((u_param_count >= 16LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many parameters\n")))))))))));
}
(void)(((((u_p_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
(void)(((((u_ty)))) = ((((1LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (26LL))))) {
(void)(((((u_advance())))));
(void)(((((u_ty)))) = ((((u_parse_type())))));
}
(void)(((((u_sig_pt[alir_idx((int64_t)(((((u_param_count))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))])))) = ((((u_ty)))));
(void)(((((u_params[alir_idx((int64_t)(((((u_param_count))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))])))) = ((((u_p_idx)))));
(void)(((((u_param_count)))) = ((((alir_addsub(u_param_count, (int64_t)0, 1LL))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL))))) {
(void)(((((u_advance())))));
} else {
(void)(((((u_more)))) = ((((0LL)))));
}
}
}
(void)(((((u_expect(((((19LL))))))))));
(void)(((((u_sig_ret)))) = ((((1LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (28LL))))) {
(void)(((((u_advance())))));
(void)(((((u_sig_ret)))) = ((((u_parse_type())))));
}
if (((((u_mode) == (2LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"extern ")))))))))));
}
(void)(((((u_emit_c_type(((((u_sig_ret))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
if (((((u_mode) == (2LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ext_")))))))))));
}
(void)(((((u_outtok(((((u_name_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"(")))))))))));
if (((((u_param_count) == (0LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"void")))))))))));
} else {
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_param_count))))) {
if (((((u_k > 0LL))))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
}
(void)(((((u_emit_c_type(((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
(void)(((((u_outtok(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
}
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
if (((((u_mode) == (2LL))))) {
(void)(((((u_sig_extern)))) = ((((1LL)))));
(void)(((((u_fn_register(((((u_name_idx)))), ((((u_sig_ret)))), ((((u_param_count))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" __asm__(\"")))))))))));
(void)(((((u_outraw(((((u_name_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"\");\n")))))))))));
} else if (((((u_mode) == (1LL))))) {
(void)(((((u_sig_extern)))) = ((((0LL)))));
(void)(((((u_fn_register(((((u_name_idx)))), ((((u_sig_ret)))), ((((u_param_count))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)" {\n")))))))))));
}

return ((((0LL))));
    return 0;
}

int64_t u_emit_function(void) {
int64_t u_k = 0;
(void)(((((u_target)))) = ((((0LL)))));
(void)(((((u_parse_signature(((((0LL))))))))));
(void)(((((u_rng_clear())))));
(void)(((((u_lp_count)))) = ((((0LL)))));
(void)(((((u_cur_ret)))) = ((((u_sig_ret)))));
(void)(((((u_enter_scope())))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_param_count))))) {
(void)(((((u_bind_sym(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))])))), ((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"    (void)")))))))))));
(void)(((((u_outtok(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))]))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_emit_block_body())))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"    return ")))))))))));
if (((((u_sig_ret >= 100LL)) && ((u_sig_ret < 200LL))))) {
(void)(((((u_outc(((((40LL))))))))));
(void)(((((u_emit_c_type(((((u_sig_ret))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"){0}")))))))))));
} else {
(void)(((((u_outs(((((((int64_t)(intptr_t)"0")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n}\n\n")))))))))));
(void)(((((u_leave_scope())))));
(void)(((((u_rng_clear())))));
(void)(((((u_lp_count)))) = ((((0LL)))));
(void)(((((u_cur_ret)))) = ((((1LL)))));
return ((((0LL))));
    return 0;
}

int64_t u_scan_enums(void) {
int64_t u_depth = 0;
int64_t u_name_idx = 0;
int64_t u_var_idx = 0;
int64_t u_more = 0;
(void)(((((u_target)))) = ((((0LL)))));
(void)(((((u_tpos)))) = ((((0LL)))));
(void)(((((u_depth)))) = ((((0LL)))));
while (((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL))))) {
if (((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (42LL))))) {
(void)(((((u_advance())))));
(void)(((((u_name_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
if ((((({ int64_t alir_c129_0 = (u_enum_slot(((((u_name_idx)))))); int64_t alir_c129_1 = (0LL); (alir_c129_0  >= alir_c129_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"type already declared\n")))))))))));
}
if (((((u_en_count >= 64LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many enum types\n")))))))))));
}
(void)(((((u_expect(((((20LL))))))))));
(void)(((((u_en_name[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_name)/sizeof(u_en_name[0])))])))) = ((((u_name_idx)))));
(void)(((((u_en_pos[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_pos)/sizeof(u_en_pos[0])))])))) = ((((u_name_idx)))));
(void)(((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))) = ((((0LL)))));
(void)(((((u_more)))) = ((((1LL)))));
while (((((u_more) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL))))) {
(void)(((((u_var_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
if ((((({ int64_t alir_c130_0 = (u_enum_variant_slot(((((u_en_count)))), ((((u_var_idx)))))); int64_t alir_c130_1 = (0LL); (alir_c130_0  >= alir_c130_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"variant already declared\n")))))))))));
}
if ((((({ int64_t alir_c131_0 = (u_variant_enum(((((u_var_idx)))))); int64_t alir_c131_1 = (0LL); (alir_c131_0  >= alir_c131_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"variant already declared\n")))))))))));
}
if (((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))] >= 32LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many variants in enum\n")))))))))));
}
(void)(((((u_en_var_tok[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_en_count, (int64_t)0, 32LL), (int64_t)0, u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))))), (int64_t)(sizeof(u_en_var_tok)/sizeof(u_en_var_tok[0])))])))) = ((((u_var_idx)))));
(void)(((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))) = ((((alir_addsub(u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))], (int64_t)0, 1LL))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL))))) {
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
(void)(((((u_more)))) = ((((0LL)))));
}
}
if (((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))]) == (0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"enum must have at least one variant\n")))))))))));
}
(void)(((((u_expect(((((21LL))))))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL))))) {
(void)(((((u_advance())))));
}
(void)(((((u_en_count)))) = ((((alir_addsub(u_en_count, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
if (((((u_depth > 0LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
return ((((0LL))));
    return 0;
}

int64_t u_scan_structs(void) {
int64_t u_depth = 0;
int64_t u_name_idx = 0;
int64_t u_field_idx = 0;
int64_t u_ty = 0;
int64_t u_fslot = 0;
int64_t u_base = 0;
(void)(((((u_target)))) = ((((0LL)))));
(void)(((((u_tpos)))) = ((((0LL)))));
(void)(((((u_depth)))) = ((((0LL)))));
while (((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL))))) {
if (((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (40LL))))) {
(void)(((((u_advance())))));
(void)(((((u_name_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
if ((((({ int64_t alir_c132_0 = (u_struct_slot(((((u_name_idx)))))); int64_t alir_c132_1 = (0LL); (alir_c132_0  >= alir_c132_1); }))) || ((({ int64_t alir_c133_0 = (u_enum_slot(((((u_name_idx)))))); int64_t alir_c133_1 = (0LL); (alir_c133_0  >= alir_c133_1); }))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"type already declared\n")))))))))));
}
if (((((u_st_count >= 64LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many struct types\n")))))))))));
}
(void)(((((u_expect(((((20LL))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"typedef struct alir_st_")))))))))));
(void)(((((u_outraw(((((u_name_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" {\n")))))))))));
(void)(((((u_st_name[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))])))) = ((((u_name_idx)))));
(void)(((((u_st_pos[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_pos)/sizeof(u_st_pos[0])))])))) = ((((u_name_idx)))));
(void)(((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))) = ((((0LL)))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL))))) {
(void)(((((u_field_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
(void)(((((u_fslot)))) = ((((u_struct_field_slot(((((u_st_count)))), ((((u_field_idx))))))))));
if (((((u_fslot >= 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"field already declared\n")))))))))));
}
if (((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))] >= 32LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many fields in struct\n")))))))))));
}
(void)(((((u_expect(((((26LL))))))))));
(void)(((((u_ty)))) = ((((u_parse_type())))));
if (((((u_ty >= 100LL)) && ((alir_addsub(u_ty, (int64_t)1, 100LL)) == (u_st_count))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"recursive struct field is not supported\n")))))))))));
}
(void)(((((u_base)))) = ((((alir_addsub(alir_muldivmod(u_st_count, (int64_t)0, 32LL), (int64_t)0, u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]))))));
(void)(((((u_st_field_tok[alir_idx((int64_t)(((((u_base))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))])))) = ((((u_field_idx)))));
(void)(((((u_st_field_ty[alir_idx((int64_t)(((((u_base))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))])))) = ((((u_ty)))));
(void)(((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))) = ((((alir_addsub(u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))], (int64_t)0, 1LL))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"    ")))))))))));
(void)(((((u_emit_c_type(((((u_ty))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" alir_f_")))))))))));
(void)(((((u_outraw(((((u_field_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
(void)(((((u_expect(((((25LL))))))))));
}
if (((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]) == (0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct must have at least one field\n")))))))))));
}
(void)(((((u_expect(((((21LL))))))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL))))) {
(void)(((((u_advance())))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)"} alir_st_")))))))))));
(void)(((((u_outraw(((((u_name_idx))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n\n")))))))))));
(void)(((((u_st_count)))) = ((((alir_addsub(u_st_count, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
if (((((u_depth > 0LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
return ((((0LL))));
    return 0;
}

int64_t u_scan_prototypes(void) {
(void)(((((u_target)))) = ((((0LL)))));
(void)(((((u_tpos)))) = ((((0LL)))));
(void)(((((u_scan_depth)))) = ((((0LL)))));
while (((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL))))) {
if (((((u_scan_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (44LL))))) {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (29LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected fungsi after ekstern\n")))))))))));
}
(void)(((((u_parse_signature(((((2LL))))))))));
} else if (((((u_scan_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (29LL))))) {
(void)(((((u_parse_signature(((((1LL))))))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_scan_depth)))) = ((((alir_addsub(u_scan_depth, (int64_t)0, 1LL))))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
(void)(((((u_scan_depth)))) = ((((alir_addsub(u_scan_depth, (int64_t)1, 1LL))))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}



}
return ((((0LL))));
    return 0;
}

int64_t u_prescan_globals(void) {
int64_t u_depth = 0;
int64_t u_name_idx = 0;
int64_t u_ty = 0;
int64_t u_base_ty = 0;
int64_t u_size_val = 0;
(void)(((((u_target)))) = ((((0LL)))));
(void)(((((u_tpos)))) = ((((0LL)))));
(void)(((((u_depth)))) = ((((0LL)))));
while (((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL))))) {
if (((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (30LL))))) {
(void)(((((u_advance())))));
(void)(((((u_name_idx)))) = ((((u_tpos)))));
(void)(((((u_expect(((((3LL))))))))));
(void)(((((u_expect(((((26LL))))))))));
(void)(((((u_ty)))) = ((((u_parse_type())))));
(void)(((((u_base_ty)))) = ((((u_ty)))));
(void)(((((u_size_val)))) = ((((0LL)))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL))))) {
if (((((u_base_ty) == (1LL))))) {
(void)(((((u_ty)))) = ((((3LL)))));
} else if (((((u_base_ty >= 100LL)) && ((u_base_ty < 200LL))))) {
(void)(((((u_ty)))) = ((((alir_addsub(200LL, (int64_t)0, u_base_ty))))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"arrays must hold int or struct\n")))))))))));
}

(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL))))) {
if (((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))) || (((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))] <= 0LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"array size must be positive\n")))))))))));
}
(void)(((((u_size_val)))) = ((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
(void)(((((u_advance())))));
} else {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected array size\n")))))))))));
}
(void)(((((u_expect(((((23LL))))))))));
}
(void)(((((u_bind_sym(((((u_name_idx)))), ((((u_ty))))))))));
if (((({ int64_t alir_e134_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e134_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e134_r = (alir_e134_0  == alir_e134_1); alir_e134_r; })))) {
if (((((u_arr_count >= 256LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arrays\n")))))))))));
}
(void)(((((u_arr_idx[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))])))) = ((((u_name_idx)))));
(void)(((((u_arr_size[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))])))) = ((((u_size_val)))));
(void)(((((u_arr_count)))) = ((((alir_addsub(u_arr_count, (int64_t)0, 1LL))))));
}
(void)(((((u_emit_c_type(((((u_ty))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
(void)(((((u_outtok(((((u_name_idx))))))))));
if (((({ int64_t alir_e135_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e135_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e135_r = (alir_e135_0  == alir_e135_1); alir_e135_r; })))) {
(void)(((((u_outs(((((((int64_t)(intptr_t)"[")))))))))));
(void)(((((u_outn(((((u_size_val))))))))));
(void)(((((u_outs(((((((int64_t)(intptr_t)"]")))))))))));
}
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL))))) {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL))))) {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
if (((((u_depth > 0LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
return ((((0LL))));
    return 0;
}

int64_t u_skip_struct(void) {
int64_t u_depth = 0;
(void)(((((u_depth)))) = ((((0LL)))));
while (((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL))))) {
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL))))) {
if (((((u_depth <= 1LL))))) {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL))))) {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
return ((((0LL))));
}
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}

}
return ((((0LL))));
    return 0;
}

int64_t u_skip_extern_decl(void) {
(void)(((((u_advance())))));
(void)(((((u_expect(((((29LL))))))))));
while (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL))))) {
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
(void)(((((u_expect(((((25LL))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_valid_include(int64_t u_idx) {
    (void)u_idx;
int64_t u_k = 0;
int64_t u_c = 0;
if (((((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]) == (0LL))))) {
return ((((0LL))));
}
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
(void)(((((u_c)))) = ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))));
if (((((u_c <= 32LL))) || (((u_c > 126LL))) || (((u_c) == (62LL))))) {
return ((((0LL))));
}
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((1LL))));
    return 0;
}

int64_t u_emit_program(void) {
(void)(((((u_tpos)))) = ((((0LL)))));
(void)(((((u_inc_count)))) = ((((0LL)))));
while (((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL))))) {
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (43LL))))) {
(void)(((((u_advance())))));
if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (2LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected header string after sertakan\n")))))))))));
}
if (((({ int64_t alir_e136_0 = (int64_t)(intptr_t)((u_valid_include(((((u_tpos))))))); int64_t alir_e136_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e136_r = (alir_e136_0  == alir_e136_1); alir_e136_r; })))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"invalid include header for sertakan\n")))))))))));
}
if (((((u_inc_count >= 64LL))))) {
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many include headers\n")))))))))));
}
(void)(((((u_inc_tok[alir_idx((int64_t)(((((u_inc_count))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))])))) = ((((u_tpos)))));
(void)(((((u_inc_count)))) = ((((alir_addsub(u_inc_count, (int64_t)0, 1LL))))));
(void)(((((u_expect(((((2LL))))))))));
(void)(((((u_expect(((((25LL))))))))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (44LL))))) {
(void)(((((u_skip_extern_decl())))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (29LL))))) {
(void)(((((u_emit_function())))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (30LL))))) {
(void)(((((u_emit_top_state())))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (40LL))))) {
(void)(((((u_skip_struct())))));
} else if (((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (42LL))))) {
(void)(((((u_skip_struct())))));
} else {
(void)(((((u_target)))) = ((((1LL)))));
(void)(((((u_emit_stmt())))));
}





}
return ((((0LL))));
    return 0;
}

int64_t u_copy_pre(void) {
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_pre_len))))) {
(void)(((((u_oadd(((((u_pre[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_pre)/sizeof(u_pre[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_copy_mb(void) {
int64_t u_k = 0;
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_mb_len))))) {
(void)(((((u_oadd(((((u_mb[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_mb)/sizeof(u_mb[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
return ((((0LL))));
    return 0;
}

int64_t u_assemble(void) {
int64_t u_i = 0;
int64_t u_k = 0;
(void)(((((u_out_len)))) = ((((0LL)))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#include <inttypes.h>\n#include <stdint.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n")))))))))));
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_inc_count))))) {
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#include <")))))))))));
(void)(((((u_k)))) = ((((0LL)))));
while (((((u_k < u_tlen[alir_idx((int64_t)(((((u_inc_tok[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))]))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))) {
(void)(((((u_oadd(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_inc_tok[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))]))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
(void)(((((u_oadds(((((((int64_t)(intptr_t)">\n")))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_oadds(((((((int64_t)(intptr_t)"\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#define ALIR_META_INIT_CAP 256u\ntypedef struct {\n    uintptr_t key;\n    int64_t size;\n    unsigned char kind;\n} alir_meta_entry;\nstatic alir_meta_entry *alir_meta_slots;\nstatic size_t alir_meta_cap;\nstatic size_t alir_meta_used;\n\nstatic inline size_t alir_meta_hash(uintptr_t key) {\n    uint64_t value = (uint64_t)key;\n    value ^= value >> 33;\n    value *= UINT64_C(0xff51afd7ed558ccd);\n    value ^= value >> 33;\n    value *= UINT64_C(0xc4ceb9fe1a85ec53);\n    value ^= value >> 33;\n    return (size_t)value;\n}\n\nstatic inline size_t alir_meta_find(alir_meta_entry *slots, size_t cap, uintptr_t key) {\n    size_t index = alir_meta_hash(key) & (cap - 1u);\n    while (slots[index].kind != 0 && slots[index].key != key) {\n        index = (index + 1u) & (cap - 1u);\n    }\n    return index;\n}\n\nstatic inline void alir_meta_grow(void) {\n    alir_meta_entry *slots;\n    size_t cap;\n    size_t i;\n    if (alir_meta_cap > SIZE_MAX / 2u) {\n        fprintf(stderr, \"alir: tabel alokasi terlalu besar\\n\");\n        exit(1);\n    }\n    cap = alir_meta_cap == 0 ? ALIR_META_INIT_CAP : alir_meta_cap * 2u;\n    slots = (alir_meta_entry *)calloc(cap, sizeof(alir_meta_entry));\n    if (slots == NULL) {\n        fprintf(stderr, \"alir: tabel alokasi gagal tumbuh\\n\");\n        exit(1);\n    }\n    for (i = 0; i < alir_meta_cap; i++) {\n        if (alir_meta_slots[i].kind != 0) {\n            size_t target = alir_meta_find(slots, cap, alir_meta_slots[i].key);\n            slots[target] = alir_meta_slots[i];\n        }\n    }\n    free(alir_meta_slots);\n    alir_meta_slots = slots;\n    alir_meta_cap = cap;\n}\n\nstatic inline void alir_meta_set(uintptr_t key, int64_t size, unsigned char kind) {\n    size_t index;\n    if (alir_meta_cap == 0 || alir_meta_used + 1u > (alir_meta_cap / 4u) * 3u) {\n        alir_meta_grow();\n    }\n    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n    if (alir_meta_slots[index].kind == 0) {\n        alir_meta_slots[index].key = key;\n        alir_meta_used += 1u;\n    }\n    alir_meta_slots[index].size = size;\n    alir_meta_slots[index].kind = kind;\n}\n\nstatic inline alir_meta_entry *alir_meta_lookup(uintptr_t key) {\n    size_t index;\n    if (alir_meta_cap == 0) {\n        return NULL;\n    }\n    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n    if (alir_meta_slots[index].kind == 0) {\n        return NULL;\n    }\n    return &alir_meta_slots[index];\n}\n\nstatic inline int64_t alir_idx(int64_t index, int64_t size) {\n    if (index < 0 || index >= size) {\n        fprintf(stderr, \"alir: index out of range\\n\");\n        exit(1);\n    }\n    return index;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline __attribute__((always_inline)) const char *alir_teks_check_len(const char *text, const char *who, size_t *length) {\n    alir_meta_entry *entry;\n    if (text == NULL) {\n        fprintf(stderr, \"alir: %s on null text\\n\", who);\n        exit(1);\n    }\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry != NULL) {\n        if (entry->kind == 4) {\n            fprintf(stderr, \"alir: %s on freed text\\n\", who);\n            exit(1);\n        }\n        if (entry->kind != 3) {\n            fprintf(stderr, \"alir: %s on invalid text\\n\", who);\n            exit(1);\n        }\n        *length = (size_t)entry->size;\n    } else {\n        *length = strlen(text);\n    }\n    return text;\n}\n\nstatic inline const char *alir_teks_check(const char *text, const char *who) {\n    alir_meta_entry *entry;\n    if (text == NULL) {\n        fprintf(stderr, \"alir: %s on null text\\n\", who);\n        exit(1);\n    }\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry != NULL) {\n        if (entry->kind == 4) {\n            fprintf(stderr, \"alir: %s on freed text\\n\", who);\n            exit(1);\n        }\n        if (entry->kind != 3) {\n            fprintf(stderr, \"alir: %s on invalid text\\n\", who);\n            exit(1);\n        }\n    }\n    return text;\n}\n\nstatic inline int64_t alir_teks_panjang(const char *text) {\n    size_t length;\n    (void)alir_teks_check_len(text, \"panjang\", &length);\n    return (int64_t)length;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_byte_teks(const char *text, int64_t index) {\n    size_t length;\n    text = alir_teks_check_len(text, \"byte_teks\", &length);\n    if (index < 0 || (uint64_t)index >= (uint64_t)length) {\n        fprintf(stderr, \"alir: byte_teks out of range\\n\");\n        exit(1);\n    }\n    return (int64_t)(unsigned char)text[index];\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_teks_eq(const char *a, const char *b) {\n    size_t la;\n    size_t lb;\n    a = alir_teks_check_len(a, \"teks_eq\", &la);\n    b = alir_teks_check_len(b, \"teks_eq\", &lb);\n    if (la != lb) {\n        return 0;\n    }\n    return (la == 0 || memcmp(a, b, la) == 0) ? 1 : 0;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_alokasi_teks(int64_t n) {\n    char *memory;\n    if (n < 0) {\n        fprintf(stderr, \"alir: alokasi_teks ukuran negatif\\n\");\n        exit(1);\n    }\n    if ((uint64_t)n > (uint64_t)SIZE_MAX - 1u) {\n        fprintf(stderr, \"alir: alokasi_teks gagal\\n\");\n        exit(1);\n    }\n    memory = (char *)malloc((size_t)n + 1u);\n    if (memory == NULL) {\n        fprintf(stderr, \"alir: alokasi_teks gagal\\n\");\n        exit(1);\n    }\n    memset(memory, 0, (size_t)n + 1u);\n    alir_meta_set((uintptr_t)memory, 0, 3);\n    return (int64_t)(intptr_t)memory;\n}\n\nstatic inline const char *alir_teks_salin(const char *text) {\n    size_t length;\n    char *copy;\n    text = alir_teks_check_len(text, \"teks_salin\", &length);\n    copy = (char *)malloc(length + 1u);\n    if (copy == NULL) {\n        fprintf(stderr, \"alir: teks_salin gagal\\n\");\n        exit(1);\n    }\n    memcpy(copy, text, length + 1u);\n    alir_meta_set((uintptr_t)copy, (int64_t)length, 3);\n    return copy;\n}\n\nstatic inline const char *alir_teks_gabung(const char *a, const char *b) {\n    size_t la;\n    size_t lb;\n    char *joined;\n    a = alir_teks_check_len(a, \"teks_gabung\", &la);\n    b = alir_teks_check_len(b, \"teks_gabung\", &lb);\n    if (la > SIZE_MAX - lb - 1u) {\n        fprintf(stderr, \"alir: teks_gabung gagal\\n\");\n        exit(1);\n    }\n    joined = (char *)malloc(la + lb + 1u);\n    if (joined == NULL) {\n        fprintf(stderr, \"alir: teks_gabung gagal\\n\");\n        exit(1);\n    }\n    memcpy(joined, a, la);\n    memcpy(joined + la, b, lb + 1u);\n    alir_meta_set((uintptr_t)joined, (int64_t)(la + lb), 3);\n    return joined;\n}\n\nstatic inline int64_t alir_bebas_teks(int64_t *slot) {\n    const char *text;\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == 0) {\n        fprintf(stderr, \"alir: bebas_teks on null text\\n\");\n        exit(1);\n    }\n    text = (const char *)(intptr_t)(*slot);\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry == NULL) {\n        fprintf(stderr, \"alir: bebas_teks on non-heap text\\n\");\n        exit(1);\n    }\n    if (entry->kind == 4) {\n        fprintf(stderr, \"alir: bebas_teks on freed text\\n\");\n        exit(1);\n    }\n    if (entry->kind != 3) {\n        fprintf(stderr, \"alir: bebas_teks on invalid text\\n\");\n        exit(1);\n    }\n    free((void *)text);\n    entry->kind = 4;\n    entry->size = 0;\n    *slot = 0;\n    return 0;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline void *alir_alok(int64_t n) {\n    void *p;\n    if (n < 0 || (uint64_t)n > (uint64_t)SIZE_MAX) {\n        fprintf(stderr, \"alir: alok ukuran tidak valid\\n\");\n        exit(1);\n    }\n    p = calloc(1u, n == 0 ? 1u : (size_t)n);\n    if (p == NULL) {\n        fprintf(stderr, \"alir: alok gagal\\n\");\n        exit(1);\n    }\n    alir_meta_set((uintptr_t)p, n, 1);\n    return p;\n}\n\nstatic inline int64_t alir_bebas(void **slot) {\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == NULL) {\n        fprintf(stderr, \"alir: bebas pada pointer kosong\\n\");\n        exit(1);\n    }\n    entry = alir_meta_lookup((uintptr_t)(*slot));\n    if (entry == NULL) {\n        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\\n\");\n        exit(1);\n    }\n    if (entry->kind == 2) {\n        fprintf(stderr, \"alir: bebas pada pointer yang sudah dibebaskan\\n\");\n        exit(1);\n    }\n    if (entry->kind != 1) {\n        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\\n\");\n        exit(1);\n    }\n    free(*slot);\n    entry->kind = 2;\n    entry->size = 0;\n    *slot = NULL;\n    return 0;\n}\n\nstatic __attribute__((noinline, unused)) int64_t alir_ptr_set(void *p, int64_t off, int64_t value) {\n    alir_meta_entry *entry;\n    if (p == NULL || off < 0 || value < 0 || value > 255) {\n        fprintf(stderr, \"alir: ptr_set di luar batas\\n\");\n        exit(1);\n    }\n    entry = alir_meta_lookup((uintptr_t)p);\n    if (entry == NULL || entry->kind != 1) {\n        if (entry != NULL && entry->kind == 2) {\n            fprintf(stderr, \"alir: ptr_set pada pointer yang sudah dibebaskan\\n\");\n        } else {\n            fprintf(stderr, \"alir: ptr_set pada pointer tidak dikenal\\n\");\n        }\n        exit(1);\n    }\n    if (off >= entry->size) {\n        fprintf(stderr, \"alir: ptr_set di luar batas\\n\");\n        exit(1);\n    }\n    ((unsigned char *)p)[off] = (unsigned char)value;\n    return value;\n}\n\nstatic __attribute__((noinline, unused)) int64_t alir_ptr_byte(void *p, int64_t off) {\n    alir_meta_entry *entry;\n    if (p == NULL || off < 0) {\n        fprintf(stderr, \"alir: ptr_byte di luar batas\\n\");\n        exit(1);\n    }\n    entry = alir_meta_lookup((uintptr_t)p);\n    if (entry == NULL || entry->kind != 1) {\n        if (entry != NULL && entry->kind == 2) {\n            fprintf(stderr, \"alir: ptr_byte pada pointer yang sudah dibebaskan\\n\");\n        } else {\n            fprintf(stderr, \"alir: ptr_byte pada pointer tidak dikenal\\n\");\n        }\n        exit(1);\n    }\n    if (off >= entry->size) {\n        fprintf(stderr, \"alir: ptr_byte di luar batas\\n\");\n        exit(1);\n    }\n    return (int64_t)((unsigned char *)p)[off];\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"typedef struct { int64_t *data; int64_t len; int64_t cap; } alir_daftar;\nstatic inline void *alir_daftar_baru(void) {\n    alir_daftar *d = (alir_daftar *)calloc(1u, sizeof(alir_daftar));\n    if (d == NULL) { fprintf(stderr, \"alir: daftar_baru gagal\\n\"); exit(1); }\n    alir_meta_set((uintptr_t)d, 0, 5);\n    return (void *)d;\n}\nstatic inline alir_daftar *alir_daftar_check(void *h) {\n    alir_meta_entry *entry;\n    if (h == NULL) { fprintf(stderr, \"alir: daftar kosong\\n\"); exit(1); }\n    entry = alir_meta_lookup((uintptr_t)h);\n    if (entry == NULL || entry->kind != 5) {\n        if (entry != NULL && entry->kind == 6) {\n            fprintf(stderr, \"alir: daftar sudah dibebaskan\\n\");\n        } else {\n            fprintf(stderr, \"alir: daftar tidak dikenal\\n\");\n        }\n        exit(1);\n    }\n    return (alir_daftar *)h;\n}\nstatic inline int64_t alir_daftar_dorong(void *h, int64_t v) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (d->len == d->cap) {\n        int64_t nc = d->cap == 0 ? 4 : d->cap * 2;\n        int64_t *nd;\n        if (nc < d->cap || (uint64_t)nc > SIZE_MAX / sizeof(int64_t)) { fprintf(stderr, \"alir: daftar terlalu besar\\n\"); exit(1); }\n        nd = (int64_t *)realloc(d->data, (size_t)nc * sizeof(int64_t));\n        if (nd == NULL) { fprintf(stderr, \"alir: daftar gagal tumbuh\\n\"); exit(1); }\n        d->data = nd; d->cap = nc;\n    }\n    d->data[d->len++] = v; return v;\n}\nstatic inline int64_t alir_daftar_panjang(void *h) {\n    alir_daftar *d = alir_daftar_check(h);\n    return d->len;\n}\nstatic inline int64_t alir_daftar_ambil(void *h, int64_t i) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\\n\"); exit(1); }\n    return d->data[i];\n}\nstatic inline int64_t alir_daftar_ubah(void *h, int64_t i, int64_t v) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\\n\"); exit(1); }\n    d->data[i] = v; return v;\n}\nstatic inline int64_t alir_daftar_bebas(void **slot) {\n    alir_daftar *d;\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == NULL) { fprintf(stderr, \"alir: daftar_bebas pada daftar kosong\\n\"); exit(1); }\n    entry = alir_meta_lookup((uintptr_t)(*slot));\n    if (entry == NULL || entry->kind != 5) {\n        if (entry != NULL && entry->kind == 6) {\n            fprintf(stderr, \"alir: daftar_bebas pada daftar yang sudah dibebaskan\\n\");\n        } else {\n            fprintf(stderr, \"alir: daftar_bebas pada daftar tidak dikenal\\n\");\n        }\n        exit(1);\n    }\n    d = (alir_daftar *)(*slot); free(d->data); free(d); entry->kind = 6; entry->size = 0; *slot = NULL; return 0;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline const char *alir_teks_dari_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t array_size) {\n    char *memory;\n    int64_t i;\n    if (buffer == NULL || start < 0 || length < 0 || start > array_size || length > array_size - start) {\n        fprintf(stderr, \"alir: teks_dari_arr di luar batas\\n\");\n        exit(1);\n    }\n    if ((uint64_t)length > (uint64_t)SIZE_MAX - 1u) {\n        fprintf(stderr, \"alir: teks_dari_arr gagal\\n\");\n        exit(1);\n    }\n    memory = (char *)malloc((size_t)length + 1u);\n    if (memory == NULL) {\n        fprintf(stderr, \"alir: teks_dari_arr gagal\\n\");\n        exit(1);\n    }\n    for (i = 0; i < length; i++) {\n        int64_t value = buffer[start + i];\n        if (value < 0 || value > 255) {\n            fprintf(stderr, \"alir: teks_dari_arr bukan byte\\n\");\n            exit(1);\n        }\n        memory[i] = (char)value;\n    }\n    memory[length] = '\\0';\n    alir_meta_set((uintptr_t)memory, length, 3);\n    return memory;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_tulis_byte(int64_t value) {\n    if (value < 0 || value > 255) {\n        fprintf(stderr, \"alir: tulis_byte out of range\\n\");\n        exit(1);\n    }\n    return (int64_t)fputc((int)value, stdout);\n}\n\nstatic inline int64_t alir_keluar(int64_t code) {\n    if (code < 0 || code > 255) {\n        fprintf(stderr, \"alir: keluar out of range\\n\");\n        exit(1);\n    }\n    exit((int)code);\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_addsub(int64_t a, int64_t op, int64_t b) {\n    int64_t result;\n    if (op == 0) {\n        if (__builtin_add_overflow(a, b, &result)) {\n            fprintf(stderr, \"alir: integer overflow\\n\");\n            exit(1);\n        }\n        return result;\n    }\n    if (__builtin_sub_overflow(a, b, &result)) {\n        fprintf(stderr, \"alir: integer overflow\\n\");\n        exit(1);\n    }\n    return result;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_muldivmod(int64_t a, int64_t op, int64_t b) {\n    int64_t result;\n    if (op == 0) {\n        if (__builtin_mul_overflow(a, b, &result)) {\n            fprintf(stderr, \"alir: integer overflow\\n\");\n            exit(1);\n        }\n        return result;\n    }\n    if (b == 0) {\n        if (op == 1) {\n            fprintf(stderr, \"alir: division by zero\\n\");\n        } else {\n            fprintf(stderr, \"alir: modulo by zero\\n\");\n        }\n        exit(1);\n    }\n    if (a == INT64_MIN && b == -1) {\n        fprintf(stderr, \"alir: integer overflow\\n\");\n        exit(1);\n    }\n    if (op == 1) {\n        return a / b;\n    }\n    return a % b;\n}\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_neg(int64_t value) {\n    if (value == INT64_MIN) {\n        fprintf(stderr, \"alir: integer overflow\\n\");\n        exit(1);\n    }\n    return -value;\n}\n\n")))))))))));
if (((((u_uses_arg) == (1LL))))) {
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int alir_argc;\nstatic char **alir_argv;\n\n")))))))))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int64_t alir_arg(int64_t index) {\n    if (index < 0 || index >= (int64_t)alir_argc) {\n        return (int64_t)(intptr_t)\"\";\n    }\n    return (int64_t)(intptr_t)alir_argv[index];\n}\n\n")))))))))));
}
if (((((u_uses_baca) == (1LL))))) {
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int64_t alir_baca_file(int64_t path, int64_t *buffer, int64_t capacity, int64_t array_size) {\n    FILE *file;\n    const char *path_text;\n    size_t path_len;\n    unsigned char chunk[4096];\n    int64_t count = 0;\n    size_t got;\n    size_t k;\n    if ((const char *)(intptr_t)path == NULL || buffer == NULL || capacity < 0 || capacity > array_size) {\n        return -1;\n    }\n    path_text = alir_teks_check_len((const char *)(intptr_t)path, \"baca_file\", &path_len);\n    if (strlen(path_text) != path_len) {\n        return -1;\n    }\n    file = fopen(path_text, \"rb\");\n    if (file == NULL) {\n        return -1;\n    }\n    while ((got = fread(chunk, 1u, sizeof(chunk), file)) > 0) {\n        if ((uint64_t)got > (uint64_t)(capacity - count)) {\n            fclose(file);\n            return -1;\n        }\n        for (k = 0; k < got; k++) {\n            buffer[count] = (int64_t)chunk[k];\n            count++;\n        }\n    }\n    if (ferror(file)) {\n        fclose(file);\n        return -1;\n    }\n    fclose(file);\n    return count;\n}\n\n")))))))))));
}
if (((((u_uses_tulis) == (1LL))))) {
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static void alir_tulis_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t capacity) {\n    unsigned char chunk[4096];\n    int64_t i;\n    int64_t n;\n    int64_t k;\n    if (buffer == NULL || start < 0 || length < 0 || start > capacity || length > capacity - start) {\n        fprintf(stderr, \"alir: tulis_arr out of range\\n\");\n        exit(1);\n    }\n    i = 0;\n    while (i < length) {\n        n = length - i;\n        if (n > 4096) {\n            n = 4096;\n        }\n        for (k = 0; k < n; k++) {\n            chunk[k] = (unsigned char)buffer[start + i + k];\n        }\n        (void)fwrite(chunk, 1u, (size_t)n, stdout);\n        i = i + n;\n    }\n}\n\n")))))))))));
}
(void)(((((u_copy_pre())))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"int main(int argc, char **argv) {\n    (void)argc;\n    (void)argv;\n")))))))))));
if (((((u_uses_arg) == (1LL))))) {
(void)(((((u_oadds(((((((int64_t)(intptr_t)"    alir_argc = argc;\n    alir_argv = argv;\n")))))))))));
}
(void)(((((u_copy_mb())))));
(void)(((((u_oadds(((((((int64_t)(intptr_t)"    return 0;\n}\n")))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_imp_fail(int64_t u_message, int64_t u_ln) {
    (void)u_message;
    (void)u_ln;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: line ")))))), "tulis_galat"), stderr))))));
(void)(((((fprintf(stderr, "%lld", (long long)(((((u_ln)))))))))));
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)": ")))))), "tulis_galat"), stderr))))));
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((u_message))))), "tulis_galat"), stderr))))));
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"\n")))))), "tulis_galat"), stderr))))));
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
return ((((0LL))));
    return 0;
}

int64_t u_imp_read(int64_t u_d, int64_t u_path) {
    (void)u_d;
    (void)u_path;
if (((((u_d) == (0LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s0)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s0)/sizeof(u_imp_s0[0])))))));
}
if (((((u_d) == (1LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s1)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s1)/sizeof(u_imp_s1[0])))))));
}
if (((((u_d) == (2LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s2)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s2)/sizeof(u_imp_s2[0])))))));
}
if (((((u_d) == (3LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s3)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s3)/sizeof(u_imp_s3[0])))))));
}
if (((((u_d) == (4LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s4)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s4)/sizeof(u_imp_s4[0])))))));
}
if (((((u_d) == (5LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s5)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s5)/sizeof(u_imp_s5[0])))))));
}
if (((((u_d) == (6LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s6)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s6)/sizeof(u_imp_s6[0])))))));
}
if (((((u_d) == (7LL))))) {
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s7)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s7)/sizeof(u_imp_s7[0])))))));
}
return ((((alir_neg(1LL)))));
    return 0;
}

int64_t u_imp_at(int64_t u_d, int64_t u_idx) {
    (void)u_d;
    (void)u_idx;
if (((((u_d) == (0LL))))) {
return ((((u_imp_s0[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s0)/sizeof(u_imp_s0[0])))]))));
}
if (((((u_d) == (1LL))))) {
return ((((u_imp_s1[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s1)/sizeof(u_imp_s1[0])))]))));
}
if (((((u_d) == (2LL))))) {
return ((((u_imp_s2[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s2)/sizeof(u_imp_s2[0])))]))));
}
if (((((u_d) == (3LL))))) {
return ((((u_imp_s3[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s3)/sizeof(u_imp_s3[0])))]))));
}
if (((((u_d) == (4LL))))) {
return ((((u_imp_s4[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s4)/sizeof(u_imp_s4[0])))]))));
}
if (((((u_d) == (5LL))))) {
return ((((u_imp_s5[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s5)/sizeof(u_imp_s5[0])))]))));
}
if (((((u_d) == (6LL))))) {
return ((((u_imp_s6[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s6)/sizeof(u_imp_s6[0])))]))));
}
return ((((u_imp_s7[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s7)/sizeof(u_imp_s7[0])))]))));
    return 0;
}

int64_t u_imp_remember(int64_t u_path) {
    (void)u_path;
int64_t u_off = 0;
int64_t u_n = 0;
int64_t u_i = 0;
(void)(((((u_off)))) = ((((u_imp_pb_len)))));
(void)(((((u_n)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
if (((((alir_addsub(u_imp_pb_len, (int64_t)0, u_n) > 131072LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: path terlalu panjang"))))), ((((0LL))))))))));
}
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_n))))) {
(void)(((((u_imp_pb[alir_idx((int64_t)(((((u_imp_pb_len))))), (int64_t)(sizeof(u_imp_pb)/sizeof(u_imp_pb[0])))])))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))))));
(void)(((((u_imp_pb_len)))) = ((((alir_addsub(u_imp_pb_len, (int64_t)0, 1LL))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
return ((((u_off))));
    return 0;
}

int64_t u_imp_same(int64_t u_off, int64_t u_len, int64_t u_path) {
    (void)u_off;
    (void)u_len;
    (void)u_path;
int64_t u_i = 0;
int64_t u_n = 0;
(void)(((((u_n)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
if (((((u_n) != (u_len))))) {
return ((((0LL))));
}
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_n))))) {
if (((({ int64_t alir_e137_0 = (int64_t)(intptr_t)((u_imp_pb[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_imp_pb)/sizeof(u_imp_pb[0])))])); int64_t alir_e137_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))); int64_t alir_e137_r = (alir_e137_0  != alir_e137_1); alir_e137_r; })))) {
return ((((0LL))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
return ((((1LL))));
    return 0;
}

int64_t u_imp_push_ex(int64_t u_c, int64_t u_ln) {
    (void)u_c;
    (void)u_ln;
if (((((u_ex_len >= 1048576LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: hasil ekspansi terlalu besar"))))), ((((u_ln))))))))));
}
(void)(((((u_ex[alir_idx((int64_t)(((((u_ex_len))))), (int64_t)(sizeof(u_ex)/sizeof(u_ex[0])))])))) = ((((u_c)))));
(void)(((((u_ex_len)))) = ((((alir_addsub(u_ex_len, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_imp_expand(int64_t u_path, int64_t u_depth, int64_t u_from_line) {
    (void)u_path;
    (void)u_depth;
    (void)u_from_line;
int64_t u_n = 0;
int64_t u_plen = 0;
int64_t u_i = 0;
int64_t u_k = 0;
int64_t u_c = 0;
int64_t u_rc = 0;
int64_t u_line = 0;
int64_t u_seen = 0;
int64_t u_start = 0;
int64_t u_wlen = 0;
int64_t u_slash = 0;
int64_t u_dlen = 0;
int64_t u_rlen = 0;
int64_t u_q = 0;
int64_t u_is_word = 0;
int64_t u_child = 0;
int64_t u_dirteks = 0;
int64_t u_relteks = 0;
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_imp_depth))))) {
if (((({ int64_t alir_e138_0 = (int64_t)(intptr_t)((u_imp_same(((((u_imp_st_off[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))])))), ((((u_imp_st_len[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))])))), ((((u_path))))))); int64_t alir_e138_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e138_r = (alir_e138_0  == alir_e138_1); alir_e138_r; })))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor siklus"))))), ((((u_from_line))))))))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_imp_hv_count))))) {
if (((({ int64_t alir_e139_0 = (int64_t)(intptr_t)((u_imp_same(((((u_imp_hv_off[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_hv_off)/sizeof(u_imp_hv_off[0])))])))), ((((u_imp_hv_len[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_hv_len)/sizeof(u_imp_hv_len[0])))])))), ((((u_path))))))); int64_t alir_e139_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e139_r = (alir_e139_0  == alir_e139_1); alir_e139_r; })))) {
return ((((0LL))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
if (((((u_depth >= 8LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor terlalu dalam"))))), ((((u_from_line))))))))));
}
(void)(((((u_plen)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
(void)(((((u_imp_st_off[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))])))) = ((((u_imp_remember(((((u_path))))))))));
(void)(((((u_imp_st_len[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))])))) = ((((u_plen)))));
(void)(((((u_imp_depth)))) = ((((alir_addsub(u_imp_depth, (int64_t)0, 1LL))))));
(void)(((((u_n)))) = ((((u_imp_read(((((u_depth)))), ((((u_path))))))))));
if (((((u_n < 0LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor tidak bisa membaca file"))))), ((((u_from_line))))))))));
}
(void)(((((u_slash)))) = ((((alir_neg(1LL))))));
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_plen))))) {
if (((({ int64_t alir_e140_0 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))); int64_t alir_e140_1 = (int64_t)(intptr_t)((47LL)); int64_t alir_e140_r = (alir_e140_0  == alir_e140_1); alir_e140_r; })))) {
(void)(((((u_slash)))) = ((((u_i)))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_dlen)))) = ((((alir_addsub(u_slash, (int64_t)0, 1LL))))));
if (((((u_dlen > 4096LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: path terlalu panjang"))))), ((((u_from_line))))))))));
}
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_dlen))))) {
(void)(((((u_imp_tmp[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0])))])))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_dirteks)))) = (((((int64_t)(intptr_t)alir_teks_dari_arr(((((u_imp_tmp)))), ((((0LL)))), ((((u_dlen)))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0]))))))));
(void)(((((u_line)))) = ((((1LL)))));
(void)(((((u_seen)))) = ((((0LL)))));
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_n))))) {
(void)(((((u_c)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
if (((((u_c) == (10LL))))) {
(void)(((((u_imp_push_ex(((((10LL)))), ((((u_line))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if (((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (13LL))))) {
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if (((((u_c) == (35LL))))) {
while (((((u_i < u_n)) && ({ int64_t alir_e141_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e141_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e141_r = (alir_e141_0  != alir_e141_1); alir_e141_r; })))) {
(void)(((((({ int64_t alir_q142_0 = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))); int64_t alir_q142_1 = ((((u_line)))); u_imp_push_ex(alir_q142_0, alir_q142_1); }))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else if (((((u_c) == (34LL))))) {
(void)(((((u_seen)))) = ((((1LL)))));
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
(void)(((((u_q)))) = ((((0LL)))));
while (((((u_i < u_n)) && ((u_q) == (0LL))))) {
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
(void)(((((u_imp_push_ex(((((u_rc)))), ((((u_line))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
if (((((u_rc) == (92LL)) && ((u_i < u_n))))) {
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
if (((((u_rc) == (10LL))))) {
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}
(void)(((((u_imp_push_ex(((((u_rc)))), ((((u_line))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if (((((u_rc) == (34LL))))) {
(void)(((((u_q)))) = ((((1LL)))));
} else if (((((u_rc) == (10LL))))) {
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}


}
} else if (((((u_is_letter(((((u_c)))))))) || (((u_is_digit(((((u_c)))))))))) {
(void)(((((u_start)))) = ((((u_i)))));
while (((((u_i < u_n)) && (((((((u_is_letter(((((u_imp_at(((((u_depth)))), ((((u_i))))))))))))) || (((u_is_digit(((((u_imp_at(((((u_depth)))), ((((u_i)))))))))))))))))))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_wlen)))) = ((((alir_addsub(u_i, (int64_t)1, u_start))))));
(void)(((((u_is_word)))) = ((((0LL)))));
if (((((u_wlen) == (5LL)) && ({ int64_t alir_e143_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_start))))))); int64_t alir_e143_1 = (int64_t)(intptr_t)((105LL)); int64_t alir_e143_r = (alir_e143_0  == alir_e143_1); alir_e143_r; }) && ({ int64_t alir_e144_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 1LL)))))))); int64_t alir_e144_1 = (int64_t)(intptr_t)((109LL)); int64_t alir_e144_r = (alir_e144_0  == alir_e144_1); alir_e144_r; }) && ({ int64_t alir_e145_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 2LL)))))))); int64_t alir_e145_1 = (int64_t)(intptr_t)((112LL)); int64_t alir_e145_r = (alir_e145_0  == alir_e145_1); alir_e145_r; }) && ({ int64_t alir_e146_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 3LL)))))))); int64_t alir_e146_1 = (int64_t)(intptr_t)((111LL)); int64_t alir_e146_r = (alir_e146_0  == alir_e146_1); alir_e146_r; }) && ({ int64_t alir_e147_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 4LL)))))))); int64_t alir_e147_1 = (int64_t)(intptr_t)((114LL)); int64_t alir_e147_r = (alir_e147_0  == alir_e147_1); alir_e147_r; })))) {
(void)(((((u_is_word)))) = ((((1LL)))));
}
if (((((u_is_word) == (1LL))))) {
if (((((u_seen) == (1LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor harus sebelum deklarasi"))))), ((((u_line))))))))));
}
(void)(((((u_q)))) = ((((0LL)))));
while (((((u_q) == (0LL))))) {
if (((((u_i < u_n)) && (((((({ int64_t alir_e148_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e148_1 = (int64_t)(intptr_t)((32LL)); int64_t alir_e148_r = (alir_e148_0  == alir_e148_1); alir_e148_r; })) || (({ int64_t alir_e149_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e149_1 = (int64_t)(intptr_t)((9LL)); int64_t alir_e149_r = (alir_e149_0  == alir_e149_1); alir_e149_r; })) || (({ int64_t alir_e150_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e150_1 = (int64_t)(intptr_t)((13LL)); int64_t alir_e150_r = (alir_e150_0  == alir_e150_1); alir_e150_r; }))))))))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if (((((u_i < u_n)) && ({ int64_t alir_e151_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e151_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e151_r = (alir_e151_0  == alir_e151_1); alir_e151_r; })))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if (((((u_i < u_n)) && ({ int64_t alir_e152_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e152_1 = (int64_t)(intptr_t)((35LL)); int64_t alir_e152_r = (alir_e152_0  == alir_e152_1); alir_e152_r; })))) {
while (((((u_i < u_n)) && ({ int64_t alir_e153_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e153_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e153_r = (alir_e153_0  != alir_e153_1); alir_e153_r; })))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else {
(void)(((((u_q)))) = ((((1LL)))));
}


}
if (((((u_i >= u_n))) || (({ int64_t alir_e154_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e154_1 = (int64_t)(intptr_t)((34LL)); int64_t alir_e154_r = (alir_e154_0  != alir_e154_1); alir_e154_r; })))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor butuh path string"))))), ((((u_line))))))))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
(void)(((((u_rlen)))) = ((((0LL)))));
while (((((u_i < u_n)) && ({ int64_t alir_e155_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e155_1 = (int64_t)(intptr_t)((34LL)); int64_t alir_e155_r = (alir_e155_0  != alir_e155_1); alir_e155_r; })))) {
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
if (((((u_rc) == (10LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor tidak ditutup"))))), ((((u_line))))))))));
}
if (((((u_rc) == (92LL)) && ((alir_addsub(u_i, (int64_t)0, 1LL) < u_n))))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
}
if (((((u_rlen >= 4096LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor terlalu panjang"))))), ((((u_line))))))))));
}
(void)(((((u_imp_tmp[alir_idx((int64_t)(((((u_rlen))))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0])))])))) = ((((u_rc)))));
(void)(((((u_rlen)))) = ((((alir_addsub(u_rlen, (int64_t)0, 1LL))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
if (((((u_i >= u_n))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor tidak ditutup"))))), ((((u_line))))))))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
if (((((u_rlen) == (0LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor kosong"))))), ((((u_line))))))))));
}
(void)(((((u_q)))) = ((((0LL)))));
while (((((u_q) == (0LL))))) {
if (((((u_i < u_n)) && (((((({ int64_t alir_e156_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e156_1 = (int64_t)(intptr_t)((32LL)); int64_t alir_e156_r = (alir_e156_0  == alir_e156_1); alir_e156_r; })) || (({ int64_t alir_e157_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e157_1 = (int64_t)(intptr_t)((9LL)); int64_t alir_e157_r = (alir_e157_0  == alir_e157_1); alir_e157_r; })) || (({ int64_t alir_e158_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e158_1 = (int64_t)(intptr_t)((13LL)); int64_t alir_e158_r = (alir_e158_0  == alir_e158_1); alir_e158_r; }))))))))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if (((((u_i < u_n)) && ({ int64_t alir_e159_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e159_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e159_r = (alir_e159_0  == alir_e159_1); alir_e159_r; })))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if (((((u_i < u_n)) && ({ int64_t alir_e160_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e160_1 = (int64_t)(intptr_t)((35LL)); int64_t alir_e160_r = (alir_e160_0  == alir_e160_1); alir_e160_r; })))) {
while (((((u_i < u_n)) && ({ int64_t alir_e161_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e161_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e161_r = (alir_e161_0  != alir_e161_1); alir_e161_r; })))) {
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else {
(void)(((((u_q)))) = ((((1LL)))));
}


}
if (((((u_i >= u_n))) || (({ int64_t alir_e162_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e162_1 = (int64_t)(intptr_t)((59LL)); int64_t alir_e162_r = (alir_e162_0  != alir_e162_1); alir_e162_r; })))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor butuh ';'"))))), ((((u_line))))))))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
(void)(((((u_relteks)))) = (((((int64_t)(intptr_t)alir_teks_dari_arr(((((u_imp_tmp)))), ((((0LL)))), ((((u_rlen)))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0]))))))));
if (((({ int64_t alir_e163_0 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_relteks))))), (int64_t)(((((0LL)))))))); int64_t alir_e163_1 = (int64_t)(intptr_t)((47LL)); int64_t alir_e163_r = (alir_e163_0  == alir_e163_1); alir_e163_r; })))) {
(void)(((((u_child)))) = ((((u_relteks)))));
(void)(((((u_imp_expand(((((u_child)))), ((((alir_addsub(u_depth, (int64_t)0, 1LL))))), ((((u_line))))))))));
(void)(((((alir_bebas_teks(&(((((u_child)))))))))));
} else {
(void)(((((u_child)))) = (((((int64_t)(intptr_t)alir_teks_gabung((const char *)(intptr_t)(((((u_dirteks))))), (const char *)(intptr_t)(((((u_relteks)))))))))));
(void)(((((alir_bebas_teks(&(((((u_relteks)))))))))));
(void)(((((u_imp_expand(((((u_child)))), ((((alir_addsub(u_depth, (int64_t)0, 1LL))))), ((((u_line))))))))));
(void)(((((alir_bebas_teks(&(((((u_child)))))))))));
}
} else {
(void)(((((u_seen)))) = ((((1LL)))));
(void)(((((u_k)))) = ((((u_start)))));
while (((((u_k < u_i))))) {
(void)(((((({ int64_t alir_q164_0 = ((((u_imp_at(((((u_depth)))), ((((u_k))))))))); int64_t alir_q164_1 = ((((u_line)))); u_imp_push_ex(alir_q164_0, alir_q164_1); }))))));
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
}
} else {
(void)(((((u_seen)))) = ((((1LL)))));
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}




}
(void)(((((alir_bebas_teks(&(((((u_dirteks)))))))))));
(void)(((((u_imp_depth)))) = ((((alir_addsub(u_imp_depth, (int64_t)1, 1LL))))));
if (((((u_imp_hv_count >= 256LL))))) {
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor terlalu banyak"))))), ((((u_from_line))))))))));
}
(void)(((((u_imp_hv_off[alir_idx((int64_t)(((((u_imp_hv_count))))), (int64_t)(sizeof(u_imp_hv_off)/sizeof(u_imp_hv_off[0])))])))) = ((((u_imp_st_off[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))])))));
(void)(((((u_imp_hv_len[alir_idx((int64_t)(((((u_imp_hv_count))))), (int64_t)(sizeof(u_imp_hv_len)/sizeof(u_imp_hv_len[0])))])))) = ((((u_imp_st_len[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))])))));
(void)(((((u_imp_hv_count)))) = ((((alir_addsub(u_imp_hv_count, (int64_t)0, 1LL))))));
return ((((0LL))));
    return 0;
}

int64_t u_imp_run(void) {
int64_t u_i = 0;
(void)(((((u_imp_depth)))) = ((((0LL)))));
(void)(((((u_imp_pb_len)))) = ((((0LL)))));
(void)(((((u_imp_hv_count)))) = ((((0LL)))));
(void)(((((u_ex_len)))) = ((((0LL)))));
if (((((u_fast_mode) == (1LL))))) {
(void)(((((({ int64_t alir_q165_0 = ((((alir_arg((int64_t)(((((2LL)))))))))); int64_t alir_q165_1 = ((((0LL)))); int64_t alir_q165_2 = ((((0LL)))); u_imp_expand(alir_q165_0, alir_q165_1, alir_q165_2); }))))));
} else {
(void)(((((({ int64_t alir_q166_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q166_1 = ((((0LL)))); int64_t alir_q166_2 = ((((0LL)))); u_imp_expand(alir_q166_0, alir_q166_1, alir_q166_2); }))))));
}
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_ex_len))))) {
(void)(((((u_src[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))) = ((((u_ex[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_ex)/sizeof(u_ex[0])))])))));
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
(void)(((((u_src_len)))) = ((((u_ex_len)))));
return ((((0LL))));
    return 0;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    alir_argc = argc;
    alir_argv = argv;
(void)(((((u_fast_mode)))) = ((((0LL)))));
if (((((({ int64_t alir_q167_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q167_1 = ((((((int64_t)(intptr_t)"--fast"))))); alir_teks_eq((const char *)(intptr_t)(alir_q167_0), (const char *)(intptr_t)(alir_q167_1)); })))))) {
(void)(((((u_fast_mode)))) = ((((1LL)))));
(void)(((((u_src_len)))) = ((((({ int64_t alir_q168_0 = ((((alir_arg((int64_t)(((((2LL)))))))))); int64_t alir_q168_2 = ((((1048576LL)))); alir_baca_file(alir_q168_0, ((((u_src)))), alir_q168_2, (int64_t)(sizeof(u_src)/sizeof(u_src[0]))); }))))));
} else {
(void)(((((u_src_len)))) = ((((({ int64_t alir_q169_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q169_2 = ((((1048576LL)))); alir_baca_file(alir_q169_0, ((((u_src)))), alir_q169_2, (int64_t)(sizeof(u_src)/sizeof(u_src[0]))); }))))));
}
if (((((u_src_len < 0LL))))) {
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: cannot read input (missing file or larger than 1048576 bytes)\n")))))), "tulis_galat"), stderr))))));
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
(void)(((((u_i)))) = ((((0LL)))));
while (((((u_i < u_src_len))))) {
if (((((u_src[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (0LL))))) {
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: NUL byte in input\n")))))), "tulis_galat"), stderr))))));
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
if (((({ int64_t alir_e170_0 = (int64_t)(intptr_t)((u_is_pipeline())); int64_t alir_e170_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e170_r = (alir_e170_0  == alir_e170_1); alir_e170_r; })))) {
(void)(((((u_compile_pipeline())))));
(void)(((((alir_tulis_arr(((((u_out)))), ((((0LL)))), ((((u_out_len)))), (int64_t)(sizeof(u_out)/sizeof(u_out[0]))))))));
(void)(((((alir_keluar((int64_t)(((((0LL)))))))))));
}
(void)(((((u_imp_run())))));
(void)(((((u_uses_arg)))) = ((((0LL)))));
(void)(((((u_uses_baca)))) = ((((0LL)))));
(void)(((((u_uses_tulis)))) = ((((0LL)))));
(void)(((((u_sig_extern)))) = ((((0LL)))));
(void)(((((u_inc_count)))) = ((((0LL)))));
(void)(((((u_sym_count)))) = ((((0LL)))));
(void)(((((u_scope_depth)))) = ((((0LL)))));
(void)(((((u_expr_depth)))) = ((((0LL)))));
(void)(((((u_seq_id)))) = ((((0LL)))));
(void)(((((u_fn_count)))) = ((((0LL)))));
(void)(((((u_cur_ret)))) = ((((1LL)))));
(void)(((((u_lex_all())))));
(void)(((((u_scan_enums())))));
(void)(((((u_scan_structs())))));
(void)(((((u_scan_prototypes())))));
(void)(((((u_prescan_globals())))));
(void)(((((u_emit_program())))));
(void)(((((u_assemble())))));
(void)(((((alir_tulis_arr(((((u_out)))), ((((0LL)))), ((((u_out_len)))), (int64_t)(sizeof(u_out)/sizeof(u_out[0]))))))));
(void)(((((alir_keluar((int64_t)(((((0LL)))))))))));
    return 0;
}
