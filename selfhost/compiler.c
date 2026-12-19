#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static _Thread_local int64_t alir_baris __attribute__((unused)) = 0;
static inline void alir_gagal(void) {
    if (alir_baris > 0) {
        fprintf(stderr, " (baris %lld)", (long long)alir_baris);
    }
    fprintf(stderr, "\n");
    exit(1);
}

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
        fprintf(stderr, "alir: tabel alokasi terlalu besar");
        alir_gagal();
    }
    cap = alir_meta_cap == 0 ? ALIR_META_INIT_CAP : alir_meta_cap * 2u;
    slots = (alir_meta_entry *)calloc(cap, sizeof(alir_meta_entry));
    if (slots == NULL) {
        fprintf(stderr, "alir: tabel alokasi gagal tumbuh");
        alir_gagal();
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
        fprintf(stderr, "alir: index out of range");
        alir_gagal();
    }
    return index;
}

static inline __attribute__((always_inline)) const char *alir_teks_check_len(const char *text, const char *who, size_t *length) {
    alir_meta_entry *entry;
    if (text == NULL) {
        fprintf(stderr, "alir: %s on null text", who);
        alir_gagal();
    }
    entry = alir_meta_lookup((uintptr_t)text);
    if (entry != NULL) {
        if (entry->kind == 4) {
            fprintf(stderr, "alir: %s on freed text", who);
            alir_gagal();
        }
        if (entry->kind != 3) {
            fprintf(stderr, "alir: %s on invalid text", who);
            alir_gagal();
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
        fprintf(stderr, "alir: %s on null text", who);
        alir_gagal();
    }
    entry = alir_meta_lookup((uintptr_t)text);
    if (entry != NULL) {
        if (entry->kind == 4) {
            fprintf(stderr, "alir: %s on freed text", who);
            alir_gagal();
        }
        if (entry->kind != 3) {
            fprintf(stderr, "alir: %s on invalid text", who);
            alir_gagal();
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
        fprintf(stderr, "alir: byte_teks out of range");
        alir_gagal();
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
        fprintf(stderr, "alir: alokasi_teks ukuran negatif");
        alir_gagal();
    }
    if ((uint64_t)n > (uint64_t)SIZE_MAX - 1u) {
        fprintf(stderr, "alir: alokasi_teks gagal");
        alir_gagal();
    }
    memory = (char *)malloc((size_t)n + 1u);
    if (memory == NULL) {
        fprintf(stderr, "alir: alokasi_teks gagal");
        alir_gagal();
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
        fprintf(stderr, "alir: teks_salin gagal");
        alir_gagal();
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
        fprintf(stderr, "alir: teks_gabung gagal");
        alir_gagal();
    }
    joined = (char *)malloc(la + lb + 1u);
    if (joined == NULL) {
        fprintf(stderr, "alir: teks_gabung gagal");
        alir_gagal();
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
        fprintf(stderr, "alir: bebas_teks on null text");
        alir_gagal();
    }
    text = (const char *)(intptr_t)(*slot);
    entry = alir_meta_lookup((uintptr_t)text);
    if (entry == NULL) {
        fprintf(stderr, "alir: bebas_teks on non-heap text");
        alir_gagal();
    }
    if (entry->kind == 4) {
        fprintf(stderr, "alir: bebas_teks on freed text");
        alir_gagal();
    }
    if (entry->kind != 3) {
        fprintf(stderr, "alir: bebas_teks on invalid text");
        alir_gagal();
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
        fprintf(stderr, "alir: alok ukuran tidak valid");
        alir_gagal();
    }
    p = calloc(1u, n == 0 ? 1u : (size_t)n);
    if (p == NULL) {
        fprintf(stderr, "alir: alok gagal");
        alir_gagal();
    }
    alir_meta_set((uintptr_t)p, n, 1);
    return p;
}

static inline int64_t alir_bebas(void **slot) {
    alir_meta_entry *entry;
    if (slot == NULL || *slot == NULL) {
        fprintf(stderr, "alir: bebas pada pointer kosong");
        alir_gagal();
    }
    entry = alir_meta_lookup((uintptr_t)(*slot));
    if (entry == NULL) {
        fprintf(stderr, "alir: bebas pada pointer tidak dikenal");
        alir_gagal();
    }
    if (entry->kind == 2) {
        fprintf(stderr, "alir: bebas pada pointer yang sudah dibebaskan");
        alir_gagal();
    }
    if (entry->kind != 1) {
        fprintf(stderr, "alir: bebas pada pointer tidak dikenal");
        alir_gagal();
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
        fprintf(stderr, "alir: ptr_set di luar batas");
        alir_gagal();
    }
    entry = alir_meta_lookup((uintptr_t)p);
    if (entry == NULL || entry->kind != 1) {
        if (entry != NULL && entry->kind == 2) {
            fprintf(stderr, "alir: ptr_set pada pointer yang sudah dibebaskan");
        } else {
            fprintf(stderr, "alir: ptr_set pada pointer tidak dikenal");
        }
        alir_gagal();
    }
    if (off >= entry->size) {
        fprintf(stderr, "alir: ptr_set di luar batas");
        alir_gagal();
    }
    ((unsigned char *)p)[off] = (unsigned char)value;
    return value;
}

static __attribute__((noinline, unused)) int64_t alir_ptr_byte(void *p, int64_t off) {
    alir_meta_entry *entry;
    if (p == NULL || off < 0) {
        fprintf(stderr, "alir: ptr_byte di luar batas");
        alir_gagal();
    }
    entry = alir_meta_lookup((uintptr_t)p);
    if (entry == NULL || entry->kind != 1) {
        if (entry != NULL && entry->kind == 2) {
            fprintf(stderr, "alir: ptr_byte pada pointer yang sudah dibebaskan");
        } else {
            fprintf(stderr, "alir: ptr_byte pada pointer tidak dikenal");
        }
        alir_gagal();
    }
    if (off >= entry->size) {
        fprintf(stderr, "alir: ptr_byte di luar batas");
        alir_gagal();
    }
    return (int64_t)((unsigned char *)p)[off];
}

typedef struct { int64_t *data; int64_t len; int64_t cap; } alir_daftar;
static inline void *alir_daftar_baru(void) {
    alir_daftar *d = (alir_daftar *)calloc(1u, sizeof(alir_daftar));
    if (d == NULL) { fprintf(stderr, "alir: daftar_baru gagal"); alir_gagal(); }
    alir_meta_set((uintptr_t)d, 0, 5);
    return (void *)d;
}
static inline alir_daftar *alir_daftar_check(void *h) {
    alir_meta_entry *entry;
    if (h == NULL) { fprintf(stderr, "alir: daftar kosong"); alir_gagal(); }
    entry = alir_meta_lookup((uintptr_t)h);
    if (entry == NULL || entry->kind != 5) {
        if (entry != NULL && entry->kind == 6) {
            fprintf(stderr, "alir: daftar sudah dibebaskan");
        } else {
            fprintf(stderr, "alir: daftar tidak dikenal");
        }
        alir_gagal();
    }
    return (alir_daftar *)h;
}
static inline int64_t alir_daftar_dorong(void *h, int64_t v) {
    alir_daftar *d = alir_daftar_check(h);
    if (d->len == d->cap) {
        int64_t nc = d->cap == 0 ? 4 : d->cap * 2;
        int64_t *nd;
        if (nc < d->cap || (uint64_t)nc > SIZE_MAX / sizeof(int64_t)) { fprintf(stderr, "alir: daftar terlalu besar"); alir_gagal(); }
        nd = (int64_t *)realloc(d->data, (size_t)nc * sizeof(int64_t));
        if (nd == NULL) { fprintf(stderr, "alir: daftar gagal tumbuh"); alir_gagal(); }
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
    if (i < 0 || i >= d->len) { fprintf(stderr, "alir: indeks daftar di luar batas"); alir_gagal(); }
    return d->data[i];
}
static inline int64_t alir_daftar_ubah(void *h, int64_t i, int64_t v) {
    alir_daftar *d = alir_daftar_check(h);
    if (i < 0 || i >= d->len) { fprintf(stderr, "alir: indeks daftar di luar batas"); alir_gagal(); }
    d->data[i] = v; return v;
}
static inline int64_t alir_daftar_bebas(void **slot) {
    alir_daftar *d;
    alir_meta_entry *entry;
    if (slot == NULL || *slot == NULL) { fprintf(stderr, "alir: daftar_bebas pada daftar kosong"); alir_gagal(); }
    entry = alir_meta_lookup((uintptr_t)(*slot));
    if (entry == NULL || entry->kind != 5) {
        if (entry != NULL && entry->kind == 6) {
            fprintf(stderr, "alir: daftar_bebas pada daftar yang sudah dibebaskan");
        } else {
            fprintf(stderr, "alir: daftar_bebas pada daftar tidak dikenal");
        }
        alir_gagal();
    }
    d = (alir_daftar *)(*slot); free(d->data); free(d); entry->kind = 6; entry->size = 0; *slot = NULL; return 0;
}

static inline const char *alir_teks_dari_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t array_size) {
    char *memory;
    int64_t i;
    if (buffer == NULL || start < 0 || length < 0 || start > array_size || length > array_size - start) {
        fprintf(stderr, "alir: teks_dari_arr di luar batas");
        alir_gagal();
    }
    if ((uint64_t)length > (uint64_t)SIZE_MAX - 1u) {
        fprintf(stderr, "alir: teks_dari_arr gagal");
        alir_gagal();
    }
    memory = (char *)malloc((size_t)length + 1u);
    if (memory == NULL) {
        fprintf(stderr, "alir: teks_dari_arr gagal");
        alir_gagal();
    }
    for (i = 0; i < length; i++) {
        int64_t value = buffer[start + i];
        if (value < 0 || value > 255) {
            fprintf(stderr, "alir: teks_dari_arr bukan byte");
            alir_gagal();
        }
        memory[i] = (char)value;
    }
    memory[length] = '\0';
    alir_meta_set((uintptr_t)memory, length, 3);
    return memory;
}

static inline int64_t alir_tulis_byte(int64_t value) {
    if (value < 0 || value > 255) {
        fprintf(stderr, "alir: tulis_byte out of range");
        alir_gagal();
    }
    return (int64_t)fputc((int)value, stdout);
}

static inline int64_t alir_keluar(int64_t code) {
    if (code < 0 || code > 255) {
        fprintf(stderr, "alir: keluar out of range");
        alir_gagal();
    }
    exit((int)code);
}

static inline int64_t alir_addsub(int64_t a, int64_t op, int64_t b) {
    int64_t result;
    if (op == 0) {
        if (__builtin_add_overflow(a, b, &result)) {
            fprintf(stderr, "alir: integer overflow");
            alir_gagal();
        }
        return result;
    }
    if (__builtin_sub_overflow(a, b, &result)) {
        fprintf(stderr, "alir: integer overflow");
        alir_gagal();
    }
    return result;
}

static inline int64_t alir_muldivmod(int64_t a, int64_t op, int64_t b) {
    int64_t result;
    if (op == 0) {
        if (__builtin_mul_overflow(a, b, &result)) {
            fprintf(stderr, "alir: integer overflow");
            alir_gagal();
        }
        return result;
    }
    if (b == 0) {
        if (op == 1) {
            fprintf(stderr, "alir: division by zero");
        } else {
            fprintf(stderr, "alir: modulo by zero");
        }
        alir_gagal();
    }
    if (a == INT64_MIN && b == -1) {
        fprintf(stderr, "alir: integer overflow");
        alir_gagal();
    }
    if (op == 1) {
        return a / b;
    }
    return a % b;
}

static inline int64_t alir_neg(int64_t value) {
    if (value == INT64_MIN) {
        fprintf(stderr, "alir: integer overflow");
        alir_gagal();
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
        fprintf(stderr, "alir: tulis_arr out of range");
        alir_gagal();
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
alir_baris = 171;
if ((alir_baris = 171, ((((u_out_len >= 2097152LL)))))) {
alir_baris = 172;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: generated program too large\n")))))), "tulis_galat"), stderr))))));
alir_baris = 173;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 175;
(void)(((((u_out[alir_idx((int64_t)(((((u_out_len))))), (int64_t)(sizeof(u_out)/sizeof(u_out[0])))])))) = ((((u_c)))));
alir_baris = 176;
(void)(((((u_out_len)))) = ((((alir_addsub(u_out_len, (int64_t)0, 1LL))))));
alir_baris = 177;
return ((((0LL))));
    return 0;
}

int64_t u_emit_text(int64_t u_s) {
    (void)u_s;
alir_baris = 181;
int64_t u_n = 0;
alir_baris = 182;
int64_t u_len = 0;
alir_baris = 183;
int64_t u_c = 0;
alir_baris = 184;
(void)(((((u_n)))) = ((((0LL)))));
alir_baris = 185;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 186;
while ((alir_baris = 186, ((((u_n < u_len)))))) {
alir_baris = 187;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_n)))))))))));
alir_baris = 188;
(void)(((((u_emit_char(((((u_c))))))))));
alir_baris = 189;
(void)(((((u_n)))) = ((((alir_addsub(u_n, (int64_t)0, 1LL))))));
}
alir_baris = 191;
return ((((0LL))));
    return 0;
}

int64_t u_emit_int(int64_t u_value) {
    (void)u_value;
alir_baris = 195;
int64_t u_digits[32LL] = {0};
alir_baris = 196;
int64_t u_count = 0;
alir_baris = 197;
int64_t u_negative = 0;
alir_baris = 198;
(void)(((((u_negative)))) = ((((0LL)))));
alir_baris = 199;
if ((alir_baris = 199, ((((u_value < 0LL)))))) {
alir_baris = 200;
(void)(((((u_negative)))) = ((((1LL)))));
alir_baris = 201;
(void)(((((u_value)))) = ((((alir_addsub(0LL, (int64_t)1, u_value))))));
}
alir_baris = 203;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 204;
if ((alir_baris = 204, ((((u_value) == (0LL)))))) {
alir_baris = 205;
(void)(((((u_emit_char(((((48LL))))))))));
}
alir_baris = 207;
while ((alir_baris = 207, ((((u_value > 0LL)))))) {
alir_baris = 208;
(void)(((((u_digits[alir_idx((int64_t)(((((u_count))))), (int64_t)(sizeof(u_digits)/sizeof(u_digits[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
alir_baris = 209;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 210;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 212;
if ((alir_baris = 212, ((((u_negative) == (1LL)))))) {
alir_baris = 213;
(void)(((((u_emit_char(((((45LL))))))))));
}
alir_baris = 215;
while ((alir_baris = 215, ((((u_count > 0LL)))))) {
alir_baris = 216;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)1, 1LL))))));
alir_baris = 217;
(void)(((((u_emit_char(((((u_digits[alir_idx((int64_t)(((((u_count))))), (int64_t)(sizeof(u_digits)/sizeof(u_digits[0])))]))))))))));
}
alir_baris = 219;
return ((((0LL))));
    return 0;
}

int64_t u_emit_op(int64_t u_op) {
    (void)u_op;
alir_baris = 223;
if ((alir_baris = 223, ((((u_op) == (0LL)))))) {
alir_baris = 224;
(void)(((((u_emit_char(((((43LL))))))))));
} else if ((alir_baris = 225, ((((u_op) == (1LL)))))) {
alir_baris = 226;
(void)(((((u_emit_char(((((45LL))))))))));
} else if ((alir_baris = 227, ((((u_op) == (2LL)))))) {
alir_baris = 228;
(void)(((((u_emit_char(((((42LL))))))))));
} else {
alir_baris = 230;
(void)(((((u_emit_char(((((47LL))))))))));
}


alir_baris = 232;
return ((((0LL))));
    return 0;
}

int64_t u_skip_ws(void) {
alir_baris = 236;
int64_t u_c = 0;
alir_baris = 237;
while ((alir_baris = 237, ((((u_pos < u_src_len)))))) {
alir_baris = 238;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 239;
if ((alir_baris = 239, ((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (10LL))) || (((u_c) == (13LL)))))) {
alir_baris = 240;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
} else {
alir_baris = 242;
return ((((0LL))));
}
}
alir_baris = 245;
return ((((0LL))));
    return 0;
}

int64_t u_match_word(int64_t u_word) {
    (void)u_word;
alir_baris = 249;
int64_t u_n = 0;
alir_baris = 250;
int64_t u_len = 0;
alir_baris = 251;
int64_t u_c = 0;
alir_baris = 252;
(void)(((((u_n)))) = ((((0LL)))));
alir_baris = 253;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_word)))))))))));
alir_baris = 254;
while ((alir_baris = 254, ((((u_n < u_len)))))) {
alir_baris = 255;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_word))))), (int64_t)(((((u_n)))))))))));
alir_baris = 256;
if ((alir_baris = 256, ((((alir_addsub(u_pos, (int64_t)0, u_n) >= u_src_len)))))) {
alir_baris = 257;
return ((((0LL))));
}
alir_baris = 259;
if ((alir_baris = 259, ((((u_src[alir_idx((int64_t)(((((alir_addsub(u_pos, (int64_t)0, u_n)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (u_c)))))) {
alir_baris = 260;
return ((((0LL))));
}
alir_baris = 262;
(void)(((((u_n)))) = ((((alir_addsub(u_n, (int64_t)0, 1LL))))));
}
alir_baris = 264;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, u_n))))));
alir_baris = 265;
return ((((1LL))));
alir_baris = 266;
return ((((0LL))));
    return 0;
}

int64_t u_match_arrow(void) {
alir_baris = 270;
if ((alir_baris = 270, ((((alir_addsub(u_pos, (int64_t)0, 1LL) >= u_src_len)))))) {
alir_baris = 271;
return ((((0LL))));
}
alir_baris = 273;
if ((alir_baris = 273, ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (45LL)))))) {
alir_baris = 274;
return ((((0LL))));
}
alir_baris = 276;
if ((alir_baris = 276, ((((u_src[alir_idx((int64_t)(((((alir_addsub(u_pos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (62LL)))))) {
alir_baris = 277;
return ((((0LL))));
}
alir_baris = 279;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 2LL))))));
alir_baris = 280;
return ((((1LL))));
    return 0;
}

int64_t u_read_int(void) {
alir_baris = 284;
int64_t u_sign = 0;
alir_baris = 285;
int64_t u_value = 0;
alir_baris = 286;
int64_t u_c = 0;
alir_baris = 287;
int64_t u_digits = 0;
alir_baris = 288;
(void)(((((u_sign)))) = ((((1LL)))));
alir_baris = 289;
(void)(((((u_value)))) = ((((0LL)))));
alir_baris = 290;
(void)(((((u_digits)))) = ((((0LL)))));
alir_baris = 291;
(void)(((((u_failed)))) = ((((0LL)))));
alir_baris = 292;
if ((alir_baris = 292, ((((u_pos < u_src_len)))))) {
alir_baris = 293;
if ((alir_baris = 293, ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL)))))) {
alir_baris = 294;
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 295;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
}
}
alir_baris = 298;
while ((alir_baris = 298, ((((u_pos < u_src_len)))))) {
alir_baris = 299;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 300;
if ((alir_baris = 300, ((((u_c < 48LL)))))) {
alir_baris = 301;
if ((alir_baris = 301, ((((u_digits) == (0LL)))))) {
alir_baris = 302;
(void)(((((u_failed)))) = ((((1LL)))));
}
alir_baris = 304;
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
}
alir_baris = 306;
if ((alir_baris = 306, ((((u_c > 57LL)))))) {
alir_baris = 307;
if ((alir_baris = 307, ((((u_digits) == (0LL)))))) {
alir_baris = 308;
(void)(((((u_failed)))) = ((((1LL)))));
}
alir_baris = 310;
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
}
alir_baris = 312;
if ((alir_baris = 312, ((((u_value > alir_muldivmod((((((alir_addsub(9223372036854775807LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 48LL)))))))))))), (int64_t)1, 10LL))))))) {
alir_baris = 313;
(void)(((((u_failed)))) = ((((1LL)))));
alir_baris = 314;
return ((((0LL))));
}
alir_baris = 316;
(void)(((((u_value)))) = ((((alir_addsub(alir_muldivmod(u_value, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_c, (int64_t)1, 48LL))))))))))));
alir_baris = 317;
(void)(((((u_digits)))) = ((((alir_addsub(u_digits, (int64_t)0, 1LL))))));
alir_baris = 318;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
}
alir_baris = 320;
if ((alir_baris = 320, ((((u_digits) == (0LL)))))) {
alir_baris = 321;
(void)(((((u_failed)))) = ((((1LL)))));
}
alir_baris = 323;
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
    return 0;
}

int64_t u_read_op(void) {
alir_baris = 327;
if ((alir_baris = 327, ((((u_match_word(((((((int64_t)(intptr_t)"tambah")))))))))))) {
alir_baris = 328;
return ((((0LL))));
}
alir_baris = 330;
if ((alir_baris = 330, ((((u_match_word(((((((int64_t)(intptr_t)"kurang")))))))))))) {
alir_baris = 331;
return ((((1LL))));
}
alir_baris = 333;
if ((alir_baris = 333, ((((u_match_word(((((((int64_t)(intptr_t)"kali")))))))))))) {
alir_baris = 334;
return ((((2LL))));
}
alir_baris = 336;
if ((alir_baris = 336, ((((u_match_word(((((((int64_t)(intptr_t)"bagi")))))))))))) {
alir_baris = 337;
return ((((3LL))));
}
alir_baris = 339;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_parse_stages(void) {
alir_baris = 343;
int64_t u_op = 0;
alir_baris = 344;
int64_t u_argument = 0;
alir_baris = 345;
(void)(((((u_stage_count)))) = ((((0LL)))));
alir_baris = 346;
(void)(((((u_skip_ws())))));
alir_baris = 347;
(void)(((((u_start)))) = ((((u_read_int())))));
alir_baris = 348;
if ((alir_baris = 348, ((((u_failed) == (1LL)))))) {
alir_baris = 349;
return ((((1LL))));
}
alir_baris = 351;
while ((alir_baris = 351, ((((1LL)))))) {
alir_baris = 352;
(void)(((((u_skip_ws())))));
alir_baris = 353;
if ((alir_baris = 353, ((({ int64_t alir_e0_0 = (int64_t)(intptr_t)((u_match_arrow())); int64_t alir_e0_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e0_r = (alir_e0_0  == alir_e0_1); alir_e0_r; }))))) {
alir_baris = 354;
return ((((2LL))));
}
alir_baris = 356;
(void)(((((u_skip_ws())))));
alir_baris = 357;
if ((alir_baris = 357, ((((u_match_word(((((((int64_t)(intptr_t)"cetak")))))))))))) {
alir_baris = 358;
(void)(((((u_skip_ws())))));
alir_baris = 359;
if ((alir_baris = 359, ((((u_pos) != (u_src_len)))))) {
alir_baris = 360;
return ((((3LL))));
}
alir_baris = 362;
return ((((0LL))));
}
alir_baris = 364;
(void)(((((u_op)))) = ((((u_read_op())))));
alir_baris = 365;
if ((alir_baris = 365, ((((u_op < 0LL)))))) {
alir_baris = 366;
return ((((4LL))));
}
alir_baris = 368;
(void)(((((u_skip_ws())))));
alir_baris = 369;
(void)(((((u_argument)))) = ((((u_read_int())))));
alir_baris = 370;
if ((alir_baris = 370, ((((u_failed) == (1LL)))))) {
alir_baris = 371;
return ((((5LL))));
}
alir_baris = 373;
if ((alir_baris = 373, ((((u_stage_count >= 512LL)))))) {
alir_baris = 374;
return ((((6LL))));
}
alir_baris = 376;
(void)(((((u_ops[alir_idx((int64_t)(((((u_stage_count))))), (int64_t)(sizeof(u_ops)/sizeof(u_ops[0])))])))) = ((((u_op)))));
alir_baris = 377;
(void)(((((u_args[alir_idx((int64_t)(((((u_stage_count))))), (int64_t)(sizeof(u_args)/sizeof(u_args[0])))])))) = ((((u_argument)))));
alir_baris = 378;
(void)(((((u_stage_count)))) = ((((alir_addsub(u_stage_count, (int64_t)0, 1LL))))));
}
alir_baris = 380;
return ((((0LL))));
    return 0;
}

int64_t u_compile_pipeline(void) {
alir_baris = 384;
(void)(((((u_pos)))) = ((((0LL)))));
alir_baris = 385;
(void)(((((u_out_len)))) = ((((0LL)))));
alir_baris = 386;
(void)(((((u_status)))) = ((((u_parse_stages())))));
alir_baris = 387;
if ((alir_baris = 387, ((((u_status) != (0LL)))))) {
alir_baris = 388;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: invalid pipeline input\n")))))), "tulis_galat"), stderr))))));
alir_baris = 389;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 391;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"#include <stdio.h>\n")))))))))));
alir_baris = 392;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"int main(void) {\n")))))))))));
alir_baris = 393;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"    printf(\"%lld\\n\", (long long)(")))))))))));
alir_baris = 394;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 395;
while ((alir_baris = 395, ((((u_i < u_stage_count)))))) {
alir_baris = 396;
(void)(((((u_emit_char(((((40LL))))))))));
alir_baris = 397;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 399;
(void)(((((u_emit_int(((((u_start))))))))));
alir_baris = 400;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 401;
while ((alir_baris = 401, ((((u_i < u_stage_count)))))) {
alir_baris = 402;
(void)(((((u_emit_char(((((32LL))))))))));
alir_baris = 403;
(void)(((((u_emit_op(((((u_ops[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_ops)/sizeof(u_ops[0])))]))))))))));
alir_baris = 404;
(void)(((((u_emit_char(((((32LL))))))))));
alir_baris = 405;
(void)(((((u_emit_int(((((u_args[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_args)/sizeof(u_args[0])))]))))))))));
alir_baris = 406;
(void)(((((u_emit_char(((((41LL))))))))));
alir_baris = 407;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 409;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"));\n    return 0;\n}\n")))))))))));
alir_baris = 410;
return ((((0LL))));
    return 0;
}

int64_t u_is_pipeline(void) {
alir_baris = 414;
int64_t u_k = 0;
alir_baris = 415;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 416;
while ((alir_baris = 416, ((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && (((((((u_src[((((u_k))))]) == (32LL))) || (((u_src[((((u_k))))]) == (9LL))) || (((u_src[((((u_k))))]) == (10LL))) || (((u_src[((((u_k))))]) == (13LL))))))))))) {
alir_baris = 417;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 419;
if ((alir_baris = 419, ((((u_k < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL)))))) {
alir_baris = 420;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 422;
if ((alir_baris = 422, ((((u_k >= u_src_len))) || ((((!u_is_digit(((((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))))))) {
alir_baris = 423;
return ((((0LL))));
}
alir_baris = 425;
while ((alir_baris = 425, ((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && ((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))))))))) {
alir_baris = 426;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 428;
while ((alir_baris = 428, ((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && (((((((u_src[((((u_k))))]) == (32LL))) || (((u_src[((((u_k))))]) == (9LL))) || (((u_src[((((u_k))))]) == (10LL))) || (((u_src[((((u_k))))]) == (13LL))))))))))) {
alir_baris = 429;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 431;
if ((alir_baris = 431, ((((alir_addsub(u_k, (int64_t)0, 1LL) < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL)) && ((u_src[alir_idx((int64_t)(((((alir_addsub(u_k, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (62LL)))))) {
alir_baris = 432;
return ((((1LL))));
}
alir_baris = 434;
return ((((0LL))));
    return 0;
}

int64_t u_fail(int64_t u_message) {
    (void)u_message;
alir_baris = 438;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: line ")))))), "tulis_galat"), stderr))))));
alir_baris = 439;
(void)(((((fprintf(stderr, "%lld", (long long)(((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))))))))));
alir_baris = 440;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)": ")))))), "tulis_galat"), stderr))))));
alir_baris = 441;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((u_message))))), "tulis_galat"), stderr))))));
alir_baris = 442;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
alir_baris = 443;
return ((((0LL))));
    return 0;
}

int64_t u_is_letter(int64_t u_c) {
    (void)u_c;
alir_baris = 447;
if ((alir_baris = 447, ((((u_c >= 97LL)) && ((u_c <= 122LL)))))) {
alir_baris = 448;
return ((((1))));
}
alir_baris = 450;
if ((alir_baris = 450, ((((u_c >= 65LL)) && ((u_c <= 90LL)))))) {
alir_baris = 451;
return ((((1))));
}
alir_baris = 453;
if ((alir_baris = 453, ((((u_c) == (95LL)))))) {
alir_baris = 454;
return ((((1))));
}
alir_baris = 456;
return ((((0))));
    return 0;
}

int64_t u_is_digit(int64_t u_c) {
    (void)u_c;
alir_baris = 460;
if ((alir_baris = 460, ((((u_c >= 48LL)) && ((u_c <= 57LL)))))) {
alir_baris = 461;
return ((((1))));
}
alir_baris = 463;
return ((((0))));
    return 0;
}

int64_t u_push_tok(int64_t u_kind, int64_t u_value, int64_t u_off, int64_t u_length) {
    (void)u_kind;
    (void)u_value;
    (void)u_off;
    (void)u_length;
alir_baris = 467;
if ((alir_baris = 467, ((((u_tcount >= 262144LL)))))) {
alir_baris = 468;
(void)(((((u_fail(((((((int64_t)(intptr_t)"input has too many tokens\n")))))))))));
}
alir_baris = 470;
(void)(((((u_tkind[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))) = ((((u_kind)))));
alir_baris = 471;
(void)(((((u_tval[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))) = ((((u_value)))));
alir_baris = 472;
(void)(((((u_toff[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))])))) = ((((u_off)))));
alir_baris = 473;
(void)(((((u_tlen[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))) = ((((u_length)))));
alir_baris = 474;
(void)(((((u_tline[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))) = ((((u_line)))));
alir_baris = 475;
(void)(((((u_tmin[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))])))) = ((((0LL)))));
alir_baris = 476;
(void)(((((u_tcount)))) = ((((alir_addsub(u_tcount, (int64_t)0, 1LL))))));
alir_baris = 477;
return ((((0LL))));
    return 0;
}

int64_t u_text_eq(int64_t u_off, int64_t u_length, int64_t u_literal) {
    (void)u_off;
    (void)u_length;
    (void)u_literal;
alir_baris = 481;
int64_t u_k = 0;
alir_baris = 482;
int64_t u_c = 0;
alir_baris = 483;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 484;
if ((alir_baris = 484, ((({ int64_t alir_e1_0 = (int64_t)(intptr_t)((u_length)); int64_t alir_e1_1 = (int64_t)(intptr_t)((alir_teks_panjang((const char *)(intptr_t)(((((u_literal)))))))); int64_t alir_e1_r = (alir_e1_0  != alir_e1_1); alir_e1_r; }))))) {
alir_baris = 485;
return ((((0LL))));
}
alir_baris = 487;
while ((alir_baris = 487, ((((u_k < u_length)))))) {
alir_baris = 488;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_literal))))), (int64_t)(((((u_k)))))))))));
alir_baris = 489;
if ((alir_baris = 489, ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_c)))))) {
alir_baris = 490;
return ((((0LL))));
}
alir_baris = 492;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 494;
return ((((1LL))));
    return 0;
}

int64_t u_kw_kind(int64_t u_off, int64_t u_length) {
    (void)u_off;
    (void)u_length;
alir_baris = 498;
if ((alir_baris = 498, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"fungsi")))))))))))) {
alir_baris = 499;
return ((((29LL))));
}
alir_baris = 501;
if ((alir_baris = 501, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"state")))))))))))) {
alir_baris = 502;
return ((((30LL))));
}
alir_baris = 504;
if ((alir_baris = 504, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"int")))))))))))) {
alir_baris = 505;
return ((((31LL))));
}
alir_baris = 507;
if ((alir_baris = 507, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"jika")))))))))))) {
alir_baris = 508;
return ((((32LL))));
}
alir_baris = 510;
if ((alir_baris = 510, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"selain")))))))))))) {
alir_baris = 511;
return ((((33LL))));
}
alir_baris = 513;
if ((alir_baris = 513, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"selama")))))))))))) {
alir_baris = 514;
return ((((34LL))));
}
alir_baris = 516;
if ((alir_baris = 516, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"kembali")))))))))))) {
alir_baris = 517;
return ((((35LL))));
}
alir_baris = 519;
if ((alir_baris = 519, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"teks")))))))))))) {
alir_baris = 520;
return ((((36LL))));
}
alir_baris = 522;
if ((alir_baris = 522, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"bool")))))))))))) {
alir_baris = 523;
return ((((37LL))));
}
alir_baris = 525;
if ((alir_baris = 525, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"benar")))))))))))) {
alir_baris = 526;
return ((((38LL))));
}
alir_baris = 528;
if ((alir_baris = 528, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"salah")))))))))))) {
alir_baris = 529;
return ((((39LL))));
}
alir_baris = 531;
if ((alir_baris = 531, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"struktur")))))))))))) {
alir_baris = 532;
return ((((40LL))));
}
alir_baris = 534;
if ((alir_baris = 534, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"enum")))))))))))) {
alir_baris = 535;
return ((((42LL))));
}
alir_baris = 537;
if ((alir_baris = 537, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"sertakan")))))))))))) {
alir_baris = 538;
return ((((43LL))));
}
alir_baris = 540;
if ((alir_baris = 540, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"ekstern")))))))))))) {
alir_baris = 541;
return ((((44LL))));
}
alir_baris = 543;
if ((alir_baris = 543, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"ptr")))))))))))) {
alir_baris = 544;
return ((((45LL))));
}
alir_baris = 546;
return ((((3LL))));
    return 0;
}

int64_t u_lex_string(void) {
alir_baris = 550;
int64_t u_c = 0;
alir_baris = 551;
int64_t u_off = 0;
alir_baris = 552;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 553;
(void)(((((u_off)))) = ((((u_text_len)))));
alir_baris = 554;
while ((alir_baris = 554, ((((1LL)))))) {
alir_baris = 555;
if ((alir_baris = 555, ((((u_spos >= u_src_len)))))) {
alir_baris = 556;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unterminated string\n")))))))))));
}
alir_baris = 558;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 559;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 560;
if ((alir_baris = 560, ((((u_c) == (34LL)))))) {
alir_baris = 561;
(void)(((((u_push_tok(((((2LL)))), ((((0LL)))), ((((u_off)))), ((((alir_addsub(u_text_len, (int64_t)1, u_off)))))))))));
alir_baris = 562;
return ((((0LL))));
}
alir_baris = 564;
if ((alir_baris = 564, ((((u_c) == (10LL))) || (((u_c) == (13LL)))))) {
alir_baris = 565;
(void)(((((u_fail(((((((int64_t)(intptr_t)"newline inside string\n")))))))))));
}
alir_baris = 567;
if ((alir_baris = 567, ((((u_c) == (92LL)))))) {
alir_baris = 568;
if ((alir_baris = 568, ((((u_spos >= u_src_len)))))) {
alir_baris = 569;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unterminated string\n")))))))))));
}
alir_baris = 571;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 572;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 573;
if ((alir_baris = 573, ((((u_c) == (110LL)))))) {
alir_baris = 574;
(void)(((((u_c)))) = ((((10LL)))));
} else if ((alir_baris = 575, ((((u_c) == (114LL)))))) {
alir_baris = 576;
(void)(((((u_c)))) = ((((13LL)))));
} else if ((alir_baris = 577, ((((u_c) == (116LL)))))) {
alir_baris = 578;
(void)(((((u_c)))) = ((((9LL)))));
} else if ((alir_baris = 579, ((((u_c) == (92LL)))))) {
alir_baris = 580;
(void)(((((u_c)))) = ((((92LL)))));
} else if ((alir_baris = 581, ((((u_c) == (34LL)))))) {
alir_baris = 582;
(void)(((((u_c)))) = ((((34LL)))));
} else {
alir_baris = 584;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bad string escape\n")))))))))));
}




}
alir_baris = 587;
if ((alir_baris = 587, (((((((((u_c < 32LL)) && ((u_c) != (10LL)) && ((u_c) != (13LL)) && ((u_c) != (9LL)))))))) || (((u_c > 126LL)))))) {
alir_baris = 588;
(void)(((((u_fail(((((((int64_t)(intptr_t)"string must use printable ASCII\n")))))))))));
}
alir_baris = 590;
if ((alir_baris = 590, ((((u_text_len >= 2097152LL)))))) {
alir_baris = 591;
(void)(((((u_fail(((((((int64_t)(intptr_t)"text buffer full\n")))))))))));
}
alir_baris = 593;
(void)(((((u_txt[alir_idx((int64_t)(((((u_text_len))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))) = ((((u_c)))));
alir_baris = 594;
(void)(((((u_text_len)))) = ((((alir_addsub(u_text_len, (int64_t)0, 1LL))))));
}
alir_baris = 596;
return ((((0LL))));
    return 0;
}

int64_t u_lex_all(void) {
alir_baris = 600;
int64_t u_c = 0;
alir_baris = 601;
int64_t u_off = 0;
alir_baris = 602;
int64_t u_val = 0;
alir_baris = 603;
int64_t u_k = 0;
alir_baris = 604;
int64_t u_len = 0;
alir_baris = 605;
int64_t u_exact = 0;
alir_baris = 606;
(void)(((((u_tcount)))) = ((((0LL)))));
alir_baris = 607;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 608;
(void)(((((u_text_len)))) = ((((0LL)))));
alir_baris = 609;
(void)(((((u_spos)))) = ((((0LL)))));
alir_baris = 610;
(void)(((((u_line)))) = ((((1LL)))));
alir_baris = 611;
while ((alir_baris = 611, ((((u_spos < u_src_len)))))) {
alir_baris = 612;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 613;
if ((alir_baris = 613, ((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (13LL))) || (((u_c) == (10LL)))))) {
alir_baris = 614;
if ((alir_baris = 614, ((((u_c) == (10LL)))))) {
alir_baris = 615;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}
alir_baris = 617;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 618, ((((u_c) == (35LL)))))) {
alir_baris = 619;
while ((alir_baris = 619, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (10LL)))))) {
alir_baris = 620;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 622, ((((u_is_digit(((((u_c))))))))))) {
alir_baris = 623;
(void)(((((u_off)))) = ((((u_spos)))));
alir_baris = 624;
while ((alir_baris = 624, ((((u_spos < u_src_len)) && ((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))))))))) {
alir_baris = 625;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
alir_baris = 627;
(void)(((((u_len)))) = ((((alir_addsub(u_spos, (int64_t)1, u_off))))));
alir_baris = 628;
if ((alir_baris = 628, ((((u_len) == (19LL)))))) {
alir_baris = 629;
(void)(((((u_exact)))) = ((((1LL)))));
alir_baris = 630;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 631;
while ((alir_baris = 631, ((((u_k < 19LL)))))) {
alir_baris = 632;
if ((alir_baris = 632, ((({ int64_t alir_e2_0 = (int64_t)(intptr_t)((u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])); int64_t alir_e2_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775808")))))), (int64_t)(((((u_k)))))))); int64_t alir_e2_r = (alir_e2_0  != alir_e2_1); alir_e2_r; }))))) {
alir_baris = 633;
(void)(((((u_exact)))) = ((((0LL)))));
}
alir_baris = 635;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 637;
if ((alir_baris = 637, ((((u_exact) == (1LL)))))) {
alir_baris = 638;
(void)(((((u_push_tok(((((1LL)))), ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))), ((((0LL)))), ((((0LL))))))))));
alir_baris = 639;
(void)(((((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_tcount, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))])))) = ((((1LL)))));
} else {
alir_baris = 641;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 642;
while ((alir_baris = 642, ((((u_k < 19LL)))))) {
alir_baris = 643;
if ((alir_baris = 643, (((({ int64_t alir_c3_0 = (u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]); int64_t alir_c3_1 = (alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775807")))))), (int64_t)(((((u_k))))))); (alir_c3_0  > alir_c3_1); })))))) {
alir_baris = 644;
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
} else if ((alir_baris = 645, (((({ int64_t alir_c4_0 = (u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]); int64_t alir_c4_1 = (alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775807")))))), (int64_t)(((((u_k))))))); (alir_c4_0  < alir_c4_1); })))))) {
alir_baris = 646;
(void)(((((u_k)))) = ((((19LL)))));
} else {
alir_baris = 648;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}

}
alir_baris = 651;
(void)(((((u_val)))) = ((((0LL)))));
alir_baris = 652;
(void)(((((u_k)))) = ((((u_off)))));
alir_baris = 653;
while ((alir_baris = 653, ((((u_k < alir_addsub(u_off, (int64_t)0, u_len))))))) {
alir_baris = 654;
(void)(((((u_val)))) = ((((alir_addsub(alir_muldivmod(u_val, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))], (int64_t)1, 48LL))))))))))));
alir_baris = 655;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 657;
(void)(((((u_push_tok(((((1LL)))), ((((u_val)))), ((((0LL)))), ((((0LL))))))))));
}
} else {
alir_baris = 660;
if ((alir_baris = 660, ((((u_len > 19LL)))))) {
alir_baris = 661;
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
}
alir_baris = 663;
(void)(((((u_val)))) = ((((0LL)))));
alir_baris = 664;
(void)(((((u_k)))) = ((((u_off)))));
alir_baris = 665;
while ((alir_baris = 665, ((((u_k < alir_addsub(u_off, (int64_t)0, u_len))))))) {
alir_baris = 666;
(void)(((((u_val)))) = ((((alir_addsub(alir_muldivmod(u_val, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))], (int64_t)1, 48LL))))))))))));
alir_baris = 667;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 669;
(void)(((((u_push_tok(((((1LL)))), ((((u_val)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 671, ((((u_is_letter(((((u_c))))))))))) {
alir_baris = 672;
(void)(((((u_off)))) = ((((u_text_len)))));
alir_baris = 673;
while ((alir_baris = 673, ((((u_spos < u_src_len)) && (((((((u_is_letter(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))) || (((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))))))))))) {
alir_baris = 674;
if ((alir_baris = 674, ((((u_text_len >= 2097152LL)))))) {
alir_baris = 675;
(void)(((((u_fail(((((((int64_t)(intptr_t)"text buffer full\n")))))))))));
}
alir_baris = 677;
(void)(((((u_txt[alir_idx((int64_t)(((((u_text_len))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 678;
(void)(((((u_text_len)))) = ((((alir_addsub(u_text_len, (int64_t)0, 1LL))))));
alir_baris = 679;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
alir_baris = 681;
(void)(((((({ int64_t alir_q5_0 = ((((u_kw_kind(((((u_off)))), ((((alir_addsub(u_text_len, (int64_t)1, u_off)))))))))); int64_t alir_q5_1 = ((((0LL)))); int64_t alir_q5_2 = ((((u_off)))); int64_t alir_q5_3 = ((((alir_addsub(u_text_len, (int64_t)1, u_off))))); u_push_tok(alir_q5_0, alir_q5_1, alir_q5_2, alir_q5_3); }))))));
} else if ((alir_baris = 682, ((((u_c) == (34LL)))))) {
alir_baris = 683;
(void)(((((u_lex_string())))));
} else {
alir_baris = 685;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 686;
if ((alir_baris = 686, ((((u_c) == (43LL)))))) {
alir_baris = 687;
(void)(((((u_push_tok(((((4LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 688, ((((u_c) == (45LL)))))) {
alir_baris = 689;
if ((alir_baris = 689, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (62LL)))))) {
alir_baris = 690;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 691;
(void)(((((u_push_tok(((((28LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 693;
(void)(((((u_push_tok(((((5LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 695, ((((u_c) == (42LL)))))) {
alir_baris = 696;
(void)(((((u_push_tok(((((6LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 697, ((((u_c) == (47LL)))))) {
alir_baris = 698;
(void)(((((u_push_tok(((((7LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 699, ((((u_c) == (37LL)))))) {
alir_baris = 700;
(void)(((((u_push_tok(((((8LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 701, ((((u_c) == (40LL)))))) {
alir_baris = 702;
(void)(((((u_push_tok(((((18LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 703, ((((u_c) == (41LL)))))) {
alir_baris = 704;
(void)(((((u_push_tok(((((19LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 705, ((((u_c) == (123LL)))))) {
alir_baris = 706;
(void)(((((u_push_tok(((((20LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 707, ((((u_c) == (125LL)))))) {
alir_baris = 708;
(void)(((((u_push_tok(((((21LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 709, ((((u_c) == (91LL)))))) {
alir_baris = 710;
(void)(((((u_push_tok(((((22LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 711, ((((u_c) == (93LL)))))) {
alir_baris = 712;
(void)(((((u_push_tok(((((23LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 713, ((((u_c) == (44LL)))))) {
alir_baris = 714;
(void)(((((u_push_tok(((((24LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 715, ((((u_c) == (59LL)))))) {
alir_baris = 716;
(void)(((((u_push_tok(((((25LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 717, ((((u_c) == (58LL)))))) {
alir_baris = 718;
(void)(((((u_push_tok(((((26LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 719, ((((u_c) == (46LL)))))) {
alir_baris = 720;
(void)(((((u_push_tok(((((41LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 721, ((((u_c) == (61LL)))))) {
alir_baris = 722;
if ((alir_baris = 722, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 723;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 724;
(void)(((((u_push_tok(((((13LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 726;
(void)(((((u_push_tok(((((27LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 728, ((((u_c) == (33LL)))))) {
alir_baris = 729;
if ((alir_baris = 729, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 730;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 731;
(void)(((((u_push_tok(((((14LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 733;
(void)(((((u_push_tok(((((17LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 735, ((((u_c) == (60LL)))))) {
alir_baris = 736;
if ((alir_baris = 736, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 737;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 738;
(void)(((((u_push_tok(((((11LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 740;
(void)(((((u_push_tok(((((9LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 742, ((((u_c) == (62LL)))))) {
alir_baris = 743;
if ((alir_baris = 743, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 744;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 745;
(void)(((((u_push_tok(((((12LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 747;
(void)(((((u_push_tok(((((10LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 749, ((((u_c) == (38LL)))))) {
alir_baris = 750;
if ((alir_baris = 750, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (38LL)))))) {
alir_baris = 751;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 752;
(void)(((((u_push_tok(((((15LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 754;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected &&\n")))))))))));
}
} else if ((alir_baris = 756, ((((u_c) == (124LL)))))) {
alir_baris = 757;
if ((alir_baris = 757, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (124LL)))))) {
alir_baris = 758;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 759;
(void)(((((u_push_tok(((((16LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 761;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected ||\n")))))))))));
}
} else {
alir_baris = 764;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unexpected character\n")))))))))));
}




















}




}
alir_baris = 768;
(void)(((((u_push_tok(((((0LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
alir_baris = 769;
return ((((0LL))));
    return 0;
}

int64_t u_outc(int64_t u_c) {
    (void)u_c;
alir_baris = 773;
int64_t u_idx = 0;
alir_baris = 774;
if ((alir_baris = 774, ((((u_sink) != (0LL)))))) {
alir_baris = 775;
return ((((0LL))));
}
alir_baris = 777;
if ((alir_baris = 777, ((((u_cap_depth > 0LL)))))) {
alir_baris = 778;
(void)(((((u_idx)))) = ((((alir_addsub(u_cap_base[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))], (int64_t)0, u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))]))))));
alir_baris = 779;
if ((alir_baris = 779, ((((u_idx >= alir_addsub(u_cap_base[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))], (int64_t)0, 8192LL))))))) {
alir_baris = 780;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too large\n")))))))))));
}
alir_baris = 782;
(void)(((((u_cap[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_cap)/sizeof(u_cap[0])))])))) = ((((u_c)))));
alir_baris = 783;
(void)(((((u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))])))) = ((((alir_addsub(u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))], (int64_t)0, 1LL))))));
} else if ((alir_baris = 784, ((((u_target) == (0LL)))))) {
alir_baris = 785;
if ((alir_baris = 785, ((((u_pre_len >= 1048576LL)))))) {
alir_baris = 786;
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
alir_baris = 788;
(void)(((((u_pre[alir_idx((int64_t)(((((u_pre_len))))), (int64_t)(sizeof(u_pre)/sizeof(u_pre[0])))])))) = ((((u_c)))));
alir_baris = 789;
(void)(((((u_pre_len)))) = ((((alir_addsub(u_pre_len, (int64_t)0, 1LL))))));
} else {
alir_baris = 791;
if ((alir_baris = 791, ((((u_mb_len >= 1048576LL)))))) {
alir_baris = 792;
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
alir_baris = 794;
(void)(((((u_mb[alir_idx((int64_t)(((((u_mb_len))))), (int64_t)(sizeof(u_mb)/sizeof(u_mb[0])))])))) = ((((u_c)))));
alir_baris = 795;
(void)(((((u_mb_len)))) = ((((alir_addsub(u_mb_len, (int64_t)0, 1LL))))));
}

alir_baris = 797;
return ((((0LL))));
    return 0;
}

int64_t u_cap_push(void) {
alir_baris = 801;
if ((alir_baris = 801, ((((u_cap_depth >= 256LL)))))) {
alir_baris = 802;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
alir_baris = 804;
(void)(((((u_cap_base[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))])))) = ((((u_cap_top)))));
alir_baris = 805;
(void)(((((u_cap_len[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))])))) = ((((0LL)))));
alir_baris = 806;
(void)(((((u_cap_top)))) = ((((alir_addsub(u_cap_top, (int64_t)0, 8192LL))))));
alir_baris = 807;
if ((alir_baris = 807, ((((u_cap_top > 2097152LL)))))) {
alir_baris = 808;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too large\n")))))))))));
}
alir_baris = 810;
(void)(((((u_cap_depth)))) = ((((alir_addsub(u_cap_depth, (int64_t)0, 1LL))))));
alir_baris = 811;
return ((((0LL))));
    return 0;
}

int64_t u_cap_pop(void) {
alir_baris = 815;
(void)(((((u_cap_depth)))) = ((((alir_addsub(u_cap_depth, (int64_t)1, 1LL))))));
alir_baris = 816;
(void)(((((u_cap_last_base)))) = ((((u_cap_base[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))])))));
alir_baris = 817;
(void)(((((u_cap_last_len)))) = ((((u_cap_len[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))])))));
alir_baris = 818;
return ((((0LL))));
    return 0;
}

int64_t u_cap_emit(int64_t u_base, int64_t u_length) {
    (void)u_base;
    (void)u_length;
alir_baris = 822;
int64_t u_k = 0;
alir_baris = 823;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 824;
while ((alir_baris = 824, ((((u_k < u_length)))))) {
alir_baris = 825;
(void)(((((u_outc(((((u_cap[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_cap)/sizeof(u_cap[0])))]))))))))));
alir_baris = 826;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 828;
return ((((0LL))));
    return 0;
}

int64_t u_oadd(int64_t u_c) {
    (void)u_c;
alir_baris = 832;
if ((alir_baris = 832, ((((u_out_len >= 2097152LL)))))) {
alir_baris = 833;
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
alir_baris = 835;
(void)(((((u_out[alir_idx((int64_t)(((((u_out_len))))), (int64_t)(sizeof(u_out)/sizeof(u_out[0])))])))) = ((((u_c)))));
alir_baris = 836;
(void)(((((u_out_len)))) = ((((alir_addsub(u_out_len, (int64_t)0, 1LL))))));
alir_baris = 837;
return ((((0LL))));
    return 0;
}

int64_t u_outs(int64_t u_s) {
    (void)u_s;
alir_baris = 841;
int64_t u_k = 0;
alir_baris = 842;
int64_t u_len = 0;
alir_baris = 843;
int64_t u_c = 0;
alir_baris = 844;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 845;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 846;
while ((alir_baris = 846, ((((u_k < u_len)))))) {
alir_baris = 847;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
alir_baris = 848;
(void)(((((u_outc(((((u_c))))))))));
alir_baris = 849;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 851;
return ((((0LL))));
    return 0;
}

int64_t u_oadds(int64_t u_s) {
    (void)u_s;
alir_baris = 855;
int64_t u_k = 0;
alir_baris = 856;
int64_t u_len = 0;
alir_baris = 857;
int64_t u_c = 0;
alir_baris = 858;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 859;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 860;
while ((alir_baris = 860, ((((u_k < u_len)))))) {
alir_baris = 861;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
alir_baris = 862;
(void)(((((u_oadd(((((u_c))))))))));
alir_baris = 863;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 865;
return ((((0LL))));
    return 0;
}

int64_t u_outn(int64_t u_value) {
    (void)u_value;
alir_baris = 869;
int64_t u_d[32LL] = {0};
alir_baris = 870;
int64_t u_cnt = 0;
alir_baris = 871;
int64_t u_neg = 0;
alir_baris = 872;
if ((alir_baris = 872, ((((u_value) == (alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))))) {
alir_baris = 873;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(-9223372036854775807LL - 1LL)")))))))))));
alir_baris = 874;
return ((((0LL))));
}
alir_baris = 876;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 877;
if ((alir_baris = 877, ((((u_value < 0LL)))))) {
alir_baris = 878;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 879;
(void)(((((u_value)))) = ((((alir_addsub(0LL, (int64_t)1, u_value))))));
}
alir_baris = 881;
(void)(((((u_cnt)))) = ((((0LL)))));
alir_baris = 882;
if ((alir_baris = 882, ((((u_value) == (0LL)))))) {
alir_baris = 883;
(void)(((((u_d[0])))) = ((((48LL)))));
alir_baris = 884;
(void)(((((u_cnt)))) = ((((1LL)))));
}
alir_baris = 886;
while ((alir_baris = 886, ((((u_value > 0LL)))))) {
alir_baris = 887;
(void)(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
alir_baris = 888;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
alir_baris = 889;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 891;
if ((alir_baris = 891, ((((u_neg) == (1LL)))))) {
alir_baris = 892;
(void)(((((u_outc(((((45LL))))))))));
}
alir_baris = 894;
while ((alir_baris = 894, ((((u_cnt > 0LL)))))) {
alir_baris = 895;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
alir_baris = 896;
(void)(((((u_outc(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
alir_baris = 898;
(void)(((((u_outs(((((((int64_t)(intptr_t)"LL")))))))))));
alir_baris = 899;
return ((((0LL))));
    return 0;
}

int64_t u_outnum(int64_t u_value) {
    (void)u_value;
alir_baris = 903;
int64_t u_d[32LL] = {0};
alir_baris = 904;
int64_t u_cnt = 0;
alir_baris = 905;
(void)(((((u_cnt)))) = ((((0LL)))));
alir_baris = 906;
if ((alir_baris = 906, ((((u_value) == (0LL)))))) {
alir_baris = 907;
(void)(((((u_outc(((((48LL))))))))));
alir_baris = 908;
return ((((0LL))));
}
alir_baris = 910;
while ((alir_baris = 910, ((((u_value > 0LL)))))) {
alir_baris = 911;
(void)(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
alir_baris = 912;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
alir_baris = 913;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 915;
while ((alir_baris = 915, ((((u_cnt > 0LL)))))) {
alir_baris = 916;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
alir_baris = 917;
(void)(((((u_outc(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
alir_baris = 919;
return ((((0LL))));
    return 0;
}

int64_t u_span_has_call(int64_t u_start, int64_t u_end) {
    (void)u_start;
    (void)u_end;
alir_baris = 926;
int64_t u_k = 0;
alir_baris = 927;
(void)(((((u_k)))) = ((((u_start)))));
alir_baris = 928;
while ((alir_baris = 928, ((((alir_addsub(u_k, (int64_t)0, 1LL) < u_end)))))) {
alir_baris = 929;
if ((alir_baris = 929, ((((u_tkind[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_k, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 930;
return ((((1LL))));
}
alir_baris = 932;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 934;
return ((((0LL))));
    return 0;
}

int64_t u_expr_has_call_here(void) {
alir_baris = 941;
int64_t u_p = 0;
alir_baris = 942;
int64_t u_depth = 0;
alir_baris = 943;
int64_t u_done = 0;
alir_baris = 944;
int64_t u_k = 0;
alir_baris = 945;
(void)(((((u_p)))) = ((((u_tpos)))));
alir_baris = 946;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 947;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 948;
while ((alir_baris = 948, ((((u_done) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 949;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 950;
if ((alir_baris = 950, ((((u_k) == (18LL))) || (((u_k) == (22LL)))))) {
alir_baris = 951;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if ((alir_baris = 952, ((((u_k) == (19LL))) || (((u_k) == (23LL)))))) {
alir_baris = 953;
if ((alir_baris = 953, ((((u_depth > 0LL)))))) {
alir_baris = 954;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
} else {
alir_baris = 956;
(void)(((((u_done)))) = ((((1LL)))));
}
} else if ((alir_baris = 958, ((((u_depth) == (0LL)) && (((((((u_k) == (15LL))) || (((u_k) == (16LL))) || (((u_k) == (20LL))) || (((u_k) == (21LL))) || (((u_k) == (24LL))) || (((u_k) == (25LL))) || (((u_k) == (26LL))) || (((u_k) == (27LL))) || (((u_k) == (28LL))) || ((((((((u_k >= 29LL)) && ((u_k) != (38LL)) && ((u_k) != (39LL)) && ((u_k) != (41LL)))))))))))))))) {
alir_baris = 959;
(void)(((((u_done)))) = ((((1LL)))));
}


alir_baris = 961;
if ((alir_baris = 961, ((((u_done) == (0LL)) && ((u_k) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 962;
return ((((1LL))));
}
alir_baris = 964;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 966;
return ((((0LL))));
    return 0;
}

int64_t u_emit_seq_var(int64_t u_id, int64_t u_idx) {
    (void)u_id;
    (void)u_idx;
alir_baris = 970;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_s")))))))))));
alir_baris = 971;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 972;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 973;
(void)(((((u_outnum(((((u_idx))))))))));
alir_baris = 974;
return ((((0LL))));
    return 0;
}

int64_t u_emit_arith_seq(int64_t u_level, int64_t u_count, int64_t u_mul) {
    (void)u_level;
    (void)u_count;
    (void)u_mul;
alir_baris = 980;
int64_t u_k = 0;
alir_baris = 981;
int64_t u_id = 0;
alir_baris = 982;
int64_t u_op = 0;
alir_baris = 983;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 984;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 985;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t ")))))))))));
alir_baris = 986;
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
alir_baris = 987;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (")))))))))));
alir_baris = 988;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 989;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 990;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 991;
while ((alir_baris = 991, ((((u_k < u_count)))))) {
alir_baris = 992;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t ")))))))))));
alir_baris = 993;
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
alir_baris = 994;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (")))))))))));
alir_baris = 995;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 996;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 997;
if ((alir_baris = 997, ((((u_k) == (0LL)))))) {
alir_baris = 998;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_r")))))))))));
alir_baris = 999;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 1000;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
} else {
alir_baris = 1002;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1003;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 1004;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
}
alir_baris = 1006;
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
alir_baris = 1007;
if ((alir_baris = 1007, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 1008;
if ((alir_baris = 1008, ((((u_mul) == (1LL)))))) {
alir_baris = 1009;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_muldivmod(")))))))))));
} else {
alir_baris = 1011;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_addsub(")))))))))));
}
alir_baris = 1013;
if ((alir_baris = 1013, ((((u_k) == (0LL)))))) {
alir_baris = 1014;
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
} else {
alir_baris = 1016;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1017;
(void)(((((u_outnum(((((u_id))))))))));
}
alir_baris = 1019;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
alir_baris = 1020;
(void)(((((u_outnum(((((u_op))))))))));
alir_baris = 1021;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 1022;
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
alir_baris = 1023;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
} else {
alir_baris = 1025;
if ((alir_baris = 1025, ((((u_k) == (0LL)))))) {
alir_baris = 1026;
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
} else {
alir_baris = 1028;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1029;
(void)(((((u_outnum(((((u_id))))))))));
}
alir_baris = 1031;
if ((alir_baris = 1031, ((((u_mul) == (1LL)))))) {
alir_baris = 1032;
if ((alir_baris = 1032, ((((u_op) == (0LL)))))) {
alir_baris = 1033;
(void)(((((u_outs(((((((int64_t)(intptr_t)" * ")))))))))));
} else if ((alir_baris = 1034, ((((u_op) == (1LL)))))) {
alir_baris = 1035;
(void)(((((u_outs(((((((int64_t)(intptr_t)" / ")))))))))));
} else {
alir_baris = 1037;
(void)(((((u_outs(((((((int64_t)(intptr_t)" % ")))))))))));
}

} else {
alir_baris = 1040;
if ((alir_baris = 1040, ((((u_op) == (0LL)))))) {
alir_baris = 1041;
(void)(((((u_outs(((((((int64_t)(intptr_t)" + ")))))))))));
} else {
alir_baris = 1043;
(void)(((((u_outs(((((((int64_t)(intptr_t)" - ")))))))))));
}
}
alir_baris = 1046;
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
alir_baris = 1047;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; ")))))))))));
}
alir_baris = 1049;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1051;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1052;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 1053;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
alir_baris = 1054;
return ((((0LL))));
    return 0;
}

int64_t u_outtok(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1058;
int64_t u_k = 0;
alir_baris = 1059;
(void)(((((u_outc(((((117LL))))))))));
alir_baris = 1060;
(void)(((((u_outc(((((95LL))))))))));
alir_baris = 1061;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1062;
while ((alir_baris = 1062, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1063;
(void)(((((u_outc(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 1064;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1066;
return ((((0LL))));
    return 0;
}

int64_t u_outraw(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1070;
int64_t u_k = 0;
alir_baris = 1071;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1072;
while ((alir_baris = 1072, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1073;
(void)(((((u_outc(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 1074;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1076;
return ((((0LL))));
    return 0;
}

int64_t u_emit_string_at(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1080;
int64_t u_k = 0;
alir_baris = 1081;
int64_t u_c = 0;
alir_baris = 1082;
(void)(((((u_outs(((((((int64_t)(intptr_t)"((int64_t)(intptr_t)\"")))))))))));
alir_baris = 1083;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1084;
while ((alir_baris = 1084, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1085;
(void)(((((u_c)))) = ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))));
alir_baris = 1086;
if ((alir_baris = 1086, ((((u_c) == (34LL)))))) {
alir_baris = 1087;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\\"")))))))))));
} else if ((alir_baris = 1088, ((((u_c) == (92LL)))))) {
alir_baris = 1089;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\\\")))))))))));
} else if ((alir_baris = 1090, ((((u_c) == (10LL)))))) {
alir_baris = 1091;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\n")))))))))));
} else if ((alir_baris = 1092, ((((u_c) == (13LL)))))) {
alir_baris = 1093;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\r")))))))))));
} else if ((alir_baris = 1094, ((((u_c) == (9LL)))))) {
alir_baris = 1095;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\t")))))))))));
} else {
alir_baris = 1097;
(void)(((((u_outc(((((u_c))))))))));
}




alir_baris = 1099;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1101;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\")")))))))))));
alir_baris = 1102;
return ((((0LL))));
    return 0;
}

int64_t u_is_name(int64_t u_idx, int64_t u_literal) {
    (void)u_idx;
    (void)u_literal;
alir_baris = 1106;
int64_t u_k = 0;
alir_baris = 1107;
int64_t u_c = 0;
alir_baris = 1108;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1109;
if ((alir_baris = 1109, ((({ int64_t alir_e6_0 = (int64_t)(intptr_t)((alir_teks_panjang((const char *)(intptr_t)(((((u_literal)))))))); int64_t alir_e6_1 = (int64_t)(intptr_t)((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])); int64_t alir_e6_r = (alir_e6_0  != alir_e6_1); alir_e6_r; }))))) {
alir_baris = 1110;
return ((((0LL))));
}
alir_baris = 1112;
while ((alir_baris = 1112, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1113;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_literal))))), (int64_t)(((((u_k)))))))))));
alir_baris = 1114;
if ((alir_baris = 1114, ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_c)))))) {
alir_baris = 1115;
return ((((0LL))));
}
alir_baris = 1117;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1119;
return ((((1LL))));
    return 0;
}

int64_t u_token_text_equal(int64_t u_a, int64_t u_b) {
    (void)u_a;
    (void)u_b;
alir_baris = 1123;
int64_t u_k = 0;
alir_baris = 1124;
if ((alir_baris = 1124, ((((u_tlen[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]) != (u_tlen[alir_idx((int64_t)(((((u_b))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1125;
return ((((0LL))));
}
alir_baris = 1127;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1128;
while ((alir_baris = 1128, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1129;
if ((alir_baris = 1129, ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_b))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))))) {
alir_baris = 1130;
return ((((0LL))));
}
alir_baris = 1132;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1134;
return ((((1LL))));
    return 0;
}

int64_t u_array_size_of(int64_t u_name_idx) {
    (void)u_name_idx;
alir_baris = 1138;
int64_t u_k = 0;
alir_baris = 1139;
int64_t u_found = 0;
alir_baris = 1140;
int64_t u_size = 0;
alir_baris = 1141;
(void)(((((u_found)))) = ((((0LL)))));
alir_baris = 1142;
(void)(((((u_size)))) = ((((0LL)))));
alir_baris = 1143;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1144;
while ((alir_baris = 1144, ((((u_k < u_arr_count)))))) {
alir_baris = 1145;
if ((alir_baris = 1145, ((((u_token_text_equal(((((u_arr_idx[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))])))), ((((u_name_idx))))))))))) {
alir_baris = 1146;
if ((alir_baris = 1146, ((((u_found) == (0LL)))))) {
alir_baris = 1147;
(void)(((((u_found)))) = ((((1LL)))));
alir_baris = 1148;
(void)(((((u_size)))) = ((((u_arr_size[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))])))));
} else if ((alir_baris = 1149, ((((u_arr_size[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))]) != (u_size)))))) {
alir_baris = 1150;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}

}
alir_baris = 1153;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1155;
if ((alir_baris = 1155, ((((u_found) == (0LL)))))) {
alir_baris = 1156;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 1158;
return ((((u_size))));
    return 0;
}

int64_t u_struct_slot(int64_t u_name_idx) {
    (void)u_name_idx;
alir_baris = 1163;
int64_t u_k = 0;
alir_baris = 1164;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1165;
while ((alir_baris = 1165, ((((u_k < u_st_count)))))) {
alir_baris = 1166;
if ((alir_baris = 1166, ((((u_token_text_equal(((((u_st_name[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))])))), ((((u_name_idx))))))))))) {
alir_baris = 1167;
return ((((u_k))));
}
alir_baris = 1169;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1171;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_struct_field_slot(int64_t u_sid, int64_t u_field_idx) {
    (void)u_sid;
    (void)u_field_idx;
alir_baris = 1175;
int64_t u_k = 0;
alir_baris = 1176;
int64_t u_base = 0;
alir_baris = 1177;
(void)(((((u_base)))) = ((((alir_muldivmod(u_sid, (int64_t)0, 32LL))))));
alir_baris = 1178;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1179;
while ((alir_baris = 1179, ((((u_k < u_st_field_n[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))))) {
alir_baris = 1180;
if ((alir_baris = 1180, ((((u_token_text_equal(((((u_st_field_tok[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))])))), ((((u_field_idx))))))))))) {
alir_baris = 1181;
return ((((alir_addsub(u_base, (int64_t)0, u_k)))));
}
alir_baris = 1183;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1185;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_enum_slot(int64_t u_name_idx) {
    (void)u_name_idx;
alir_baris = 1189;
int64_t u_k = 0;
alir_baris = 1190;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1191;
while ((alir_baris = 1191, ((((u_k < u_en_count)))))) {
alir_baris = 1192;
if ((alir_baris = 1192, ((((u_token_text_equal(((((u_en_name[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_en_name)/sizeof(u_en_name[0])))])))), ((((u_name_idx))))))))))) {
alir_baris = 1193;
return ((((u_k))));
}
alir_baris = 1195;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1197;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_enum_variant_slot(int64_t u_eid, int64_t u_tok_idx) {
    (void)u_eid;
    (void)u_tok_idx;
alir_baris = 1201;
int64_t u_k = 0;
alir_baris = 1202;
int64_t u_base = 0;
alir_baris = 1203;
(void)(((((u_base)))) = ((((alir_muldivmod(u_eid, (int64_t)0, 32LL))))));
alir_baris = 1204;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1205;
while ((alir_baris = 1205, ((((u_k < u_en_var_n[alir_idx((int64_t)(((((u_eid))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))))) {
alir_baris = 1206;
if ((alir_baris = 1206, ((((u_token_text_equal(((((u_en_var_tok[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_en_var_tok)/sizeof(u_en_var_tok[0])))])))), ((((u_tok_idx))))))))))) {
alir_baris = 1207;
return ((((alir_addsub(u_base, (int64_t)0, u_k)))));
}
alir_baris = 1209;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1211;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_variant_enum(int64_t u_tok_idx) {
    (void)u_tok_idx;
alir_baris = 1215;
int64_t u_e = 0;
alir_baris = 1216;
(void)(((((u_e)))) = ((((0LL)))));
alir_baris = 1217;
while ((alir_baris = 1217, ((((u_e < u_en_count)))))) {
alir_baris = 1218;
if ((alir_baris = 1218, (((({ int64_t alir_c7_0 = (u_enum_variant_slot(((((u_e)))), ((((u_tok_idx)))))); int64_t alir_c7_1 = (0LL); (alir_c7_0  >= alir_c7_1); })))))) {
alir_baris = 1219;
return ((((u_e))));
}
alir_baris = 1221;
(void)(((((u_e)))) = ((((alir_addsub(u_e, (int64_t)0, 1LL))))));
}
alir_baris = 1223;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_is_array_type(int64_t u_ty) {
    (void)u_ty;
alir_baris = 1227;
if ((alir_baris = 1227, ((((u_ty) == (3LL))) || ((((((((u_ty >= 300LL)) && ((u_ty < 400LL))))))))))) {
alir_baris = 1228;
return ((((1LL))));
}
alir_baris = 1230;
return ((((0LL))));
    return 0;
}

int64_t u_array_element_type(int64_t u_ty) {
    (void)u_ty;
alir_baris = 1234;
if ((alir_baris = 1234, ((((u_ty) == (3LL)))))) {
alir_baris = 1235;
return ((((1LL))));
}
alir_baris = 1237;
return (((((((((alir_addsub(u_ty, (int64_t)1, 200LL))))))))));
    return 0;
}

int64_t u_emit_c_type(int64_t u_ty) {
    (void)u_ty;
alir_baris = 1241;
if ((alir_baris = 1241, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 1242;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_st_")))))))))));
alir_baris = 1243;
(void)(((((u_outraw(((((u_st_name[alir_idx((int64_t)(((((alir_addsub(u_ty, (int64_t)1, 100LL)))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))]))))))))));
} else if ((alir_baris = 1244, ((((u_ty >= 300LL)) && ((u_ty < 400LL)))))) {
alir_baris = 1245;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_st_")))))))))));
alir_baris = 1246;
(void)(((((u_outraw(((((u_st_name[alir_idx((int64_t)(((((alir_addsub(u_ty, (int64_t)1, 300LL)))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))]))))))))));
} else if ((alir_baris = 1247, ((((u_ty) == (5LL))) || (((u_ty) == (6LL)))))) {
alir_baris = 1248;
(void)(((((u_outs(((((((int64_t)(intptr_t)"void *")))))))))));
} else {
alir_baris = 1250;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t")))))))))));
}


alir_baris = 1252;
return ((((0LL))));
    return 0;
}

int64_t u_parse_type(void) {
alir_baris = 1256;
int64_t u_sid = 0;
alir_baris = 1257;
if ((alir_baris = 1257, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (31LL)))))) {
alir_baris = 1258;
(void)(((((u_advance())))));
alir_baris = 1259;
return ((((1LL))));
}
alir_baris = 1261;
if ((alir_baris = 1261, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (45LL)))))) {
alir_baris = 1262;
(void)(((((u_advance())))));
alir_baris = 1263;
return ((((5LL))));
}
alir_baris = 1265;
if ((alir_baris = 1265, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (36LL)))))) {
alir_baris = 1266;
(void)(((((u_advance())))));
alir_baris = 1267;
return ((((2LL))));
}
alir_baris = 1269;
if ((alir_baris = 1269, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (37LL)))))) {
alir_baris = 1270;
(void)(((((u_advance())))));
alir_baris = 1271;
return ((((4LL))));
}
alir_baris = 1273;
if ((alir_baris = 1273, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ({ int64_t alir_e8_0 = (int64_t)(intptr_t)((u_is_name(((((u_tpos)))), ((((((int64_t)(intptr_t)"daftar_int")))))))); int64_t alir_e8_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e8_r = (alir_e8_0  == alir_e8_1); alir_e8_r; }))))) {
alir_baris = 1274;
(void)(((((u_advance())))));
alir_baris = 1275;
return ((((6LL))));
}
alir_baris = 1277;
if ((alir_baris = 1277, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)))))) {
alir_baris = 1278;
(void)(((((u_sid)))) = ((((u_struct_slot(((((u_tpos))))))))));
alir_baris = 1279;
if ((alir_baris = 1279, ((((u_sid >= 0LL)))))) {
alir_baris = 1280;
if ((alir_baris = 1280, ((((u_st_pos[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_pos)/sizeof(u_st_pos[0])))] >= u_tpos)))))) {
alir_baris = 1281;
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct used before its declaration\n")))))))))));
}
alir_baris = 1283;
(void)(((((u_advance())))));
alir_baris = 1284;
return ((((alir_addsub(100LL, (int64_t)0, u_sid)))));
}
alir_baris = 1286;
(void)(((((u_sid)))) = ((((u_enum_slot(((((u_tpos))))))))));
alir_baris = 1287;
if ((alir_baris = 1287, ((((u_sid >= 0LL)))))) {
alir_baris = 1288;
if ((alir_baris = 1288, ((((u_en_pos[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_en_pos)/sizeof(u_en_pos[0])))] >= u_tpos)))))) {
alir_baris = 1289;
(void)(((((u_fail(((((((int64_t)(intptr_t)"enum used before its declaration\n")))))))))));
}
alir_baris = 1291;
(void)(((((u_advance())))));
alir_baris = 1292;
return ((((alir_addsub(200LL, (int64_t)0, u_sid)))));
}
alir_baris = 1294;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown type\n")))))))))));
}
alir_baris = 1296;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected type int, teks, bool, struktur, or enum\n")))))))))));
alir_baris = 1297;
return ((((1LL))));
    return 0;
}

int64_t u_lookup_sym(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1301;
int64_t u_k = 0;
alir_baris = 1302;
if ((alir_baris = 1302, ((((u_scope_depth) == (0LL)) && (({ int64_t alir_c9_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c9_1 = (0LL); (alir_c9_0  >= alir_c9_1); })))))) {
alir_baris = 1303;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
alir_baris = 1305;
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
alir_baris = 1306;
while ((alir_baris = 1306, ((((u_k >= 0LL)))))) {
alir_baris = 1307;
if ((alir_baris = 1307, ((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1308;
return ((((u_sym_ty[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_ty)/sizeof(u_sym_ty[0])))]))));
}
alir_baris = 1310;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 1312;
return ((((0LL))));
    return 0;
}

int64_t u_is_builtin_name(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1319;
if ((alir_baris = 1319, ((({ int64_t alir_e10_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak")))))))); int64_t alir_e10_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e10_r = (alir_e10_0  == alir_e10_1); alir_e10_r; })) || (({ int64_t alir_e11_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak_teks")))))))); int64_t alir_e11_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e11_r = (alir_e11_0  == alir_e11_1); alir_e11_r; })) || (({ int64_t alir_e12_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_teks")))))))); int64_t alir_e12_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e12_r = (alir_e12_0  == alir_e12_1); alir_e12_r; }))))) {
alir_baris = 1320;
return ((((1LL))));
}
alir_baris = 1322;
if ((alir_baris = 1322, ((({ int64_t alir_e13_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat")))))))); int64_t alir_e13_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e13_r = (alir_e13_0  == alir_e13_1); alir_e13_r; })) || (({ int64_t alir_e14_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat_int")))))))); int64_t alir_e14_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e14_r = (alir_e14_0  == alir_e14_1); alir_e14_r; })) || (({ int64_t alir_e15_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_byte")))))))); int64_t alir_e15_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e15_r = (alir_e15_0  == alir_e15_1); alir_e15_r; }))))) {
alir_baris = 1323;
return ((((1LL))));
}
alir_baris = 1325;
if ((alir_baris = 1325, ((({ int64_t alir_e16_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_arr")))))))); int64_t alir_e16_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e16_r = (alir_e16_0  == alir_e16_1); alir_e16_r; })) || (({ int64_t alir_e17_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"panjang")))))))); int64_t alir_e17_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e17_r = (alir_e17_0  == alir_e17_1); alir_e17_r; })) || (({ int64_t alir_e18_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"byte_teks")))))))); int64_t alir_e18_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e18_r = (alir_e18_0  == alir_e18_1); alir_e18_r; }))))) {
alir_baris = 1326;
return ((((1LL))));
}
alir_baris = 1328;
if ((alir_baris = 1328, ((({ int64_t alir_e19_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_eq")))))))); int64_t alir_e19_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e19_r = (alir_e19_0  == alir_e19_1); alir_e19_r; })) || (({ int64_t alir_e20_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"baca_file")))))))); int64_t alir_e20_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e20_r = (alir_e20_0  == alir_e20_1); alir_e20_r; })) || (({ int64_t alir_e21_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"arg")))))))); int64_t alir_e21_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e21_r = (alir_e21_0  == alir_e21_1); alir_e21_r; }))))) {
alir_baris = 1329;
return ((((1LL))));
}
alir_baris = 1331;
if ((alir_baris = 1331, ((({ int64_t alir_e22_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"argc")))))))); int64_t alir_e22_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e22_r = (alir_e22_0  == alir_e22_1); alir_e22_r; })) || (({ int64_t alir_e23_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"keluar")))))))); int64_t alir_e23_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e23_r = (alir_e23_0  == alir_e23_1); alir_e23_r; }))))) {
alir_baris = 1332;
return ((((1LL))));
}
alir_baris = 1334;
if ((alir_baris = 1334, ((({ int64_t alir_e24_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alokasi_teks")))))))); int64_t alir_e24_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e24_r = (alir_e24_0  == alir_e24_1); alir_e24_r; })) || (({ int64_t alir_e25_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_salin")))))))); int64_t alir_e25_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e25_r = (alir_e25_0  == alir_e25_1); alir_e25_r; }))))) {
alir_baris = 1335;
return ((((1LL))));
}
alir_baris = 1337;
if ((alir_baris = 1337, ((({ int64_t alir_e26_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_gabung")))))))); int64_t alir_e26_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e26_r = (alir_e26_0  == alir_e26_1); alir_e26_r; })) || (({ int64_t alir_e27_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas_teks")))))))); int64_t alir_e27_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e27_r = (alir_e27_0  == alir_e27_1); alir_e27_r; }))))) {
alir_baris = 1338;
return ((((1LL))));
}
alir_baris = 1340;
if ((alir_baris = 1340, ((({ int64_t alir_e28_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_dari_arr")))))))); int64_t alir_e28_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e28_r = (alir_e28_0  == alir_e28_1); alir_e28_r; }))))) {
alir_baris = 1341;
return ((((1LL))));
}
alir_baris = 1343;
if ((alir_baris = 1343, ((({ int64_t alir_e29_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alok")))))))); int64_t alir_e29_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e29_r = (alir_e29_0  == alir_e29_1); alir_e29_r; })) || (({ int64_t alir_e30_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas")))))))); int64_t alir_e30_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e30_r = (alir_e30_0  == alir_e30_1); alir_e30_r; }))))) {
alir_baris = 1344;
return ((((1LL))));
}
alir_baris = 1346;
if ((alir_baris = 1346, ((({ int64_t alir_e31_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_set")))))))); int64_t alir_e31_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e31_r = (alir_e31_0  == alir_e31_1); alir_e31_r; })) || (({ int64_t alir_e32_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_byte")))))))); int64_t alir_e32_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e32_r = (alir_e32_0  == alir_e32_1); alir_e32_r; }))))) {
alir_baris = 1347;
return ((((1LL))));
}
alir_baris = 1349;
if ((alir_baris = 1349, ((({ int64_t alir_e33_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_baru")))))))); int64_t alir_e33_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e33_r = (alir_e33_0  == alir_e33_1); alir_e33_r; })) || (({ int64_t alir_e34_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_dorong")))))))); int64_t alir_e34_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e34_r = (alir_e34_0  == alir_e34_1); alir_e34_r; })) || (({ int64_t alir_e35_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ambil")))))))); int64_t alir_e35_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e35_r = (alir_e35_0  == alir_e35_1); alir_e35_r; }))))) {
alir_baris = 1350;
return ((((1LL))));
}
alir_baris = 1352;
if ((alir_baris = 1352, ((({ int64_t alir_e36_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ubah")))))))); int64_t alir_e36_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e36_r = (alir_e36_0  == alir_e36_1); alir_e36_r; })) || (({ int64_t alir_e37_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_panjang")))))))); int64_t alir_e37_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e37_r = (alir_e37_0  == alir_e37_1); alir_e37_r; })) || (({ int64_t alir_e38_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_bebas")))))))); int64_t alir_e38_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e38_r = (alir_e38_0  == alir_e38_1); alir_e38_r; }))))) {
alir_baris = 1353;
return ((((1LL))));
}
alir_baris = 1355;
return ((((0LL))));
    return 0;
}

int64_t u_is_c_reserved_name(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1359;
int64_t u_k = 0;
alir_baris = 1360;
if ((alir_baris = 1360, ((((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))] >= 5LL)))))) {
alir_baris = 1361;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1362;
while ((alir_baris = 1362, ((((u_k < 5LL)) && ({ int64_t alir_e39_0 = (int64_t)(intptr_t)((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])); int64_t alir_e39_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"alir_")))))), (int64_t)(((((u_k)))))))); int64_t alir_e39_r = (alir_e39_0  == alir_e39_1); alir_e39_r; }))))) {
alir_baris = 1363;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1365;
if ((alir_baris = 1365, ((((u_k) == (5LL)))))) {
alir_baris = 1366;
return ((((1LL))));
}
}
alir_baris = 1369;
if ((alir_baris = 1369, ((({ int64_t alir_e40_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"auto")))))))); int64_t alir_e40_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e40_r = (alir_e40_0  == alir_e40_1); alir_e40_r; })) || (({ int64_t alir_e41_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"break")))))))); int64_t alir_e41_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e41_r = (alir_e41_0  == alir_e41_1); alir_e41_r; })) || (({ int64_t alir_e42_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"case")))))))); int64_t alir_e42_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e42_r = (alir_e42_0  == alir_e42_1); alir_e42_r; }))))) {
alir_baris = 1370;
return ((((1LL))));
}
alir_baris = 1372;
if ((alir_baris = 1372, ((({ int64_t alir_e43_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"char")))))))); int64_t alir_e43_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e43_r = (alir_e43_0  == alir_e43_1); alir_e43_r; })) || (({ int64_t alir_e44_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"const")))))))); int64_t alir_e44_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e44_r = (alir_e44_0  == alir_e44_1); alir_e44_r; })) || (({ int64_t alir_e45_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"continue")))))))); int64_t alir_e45_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e45_r = (alir_e45_0  == alir_e45_1); alir_e45_r; }))))) {
alir_baris = 1373;
return ((((1LL))));
}
alir_baris = 1375;
if ((alir_baris = 1375, ((({ int64_t alir_e46_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"default")))))))); int64_t alir_e46_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e46_r = (alir_e46_0  == alir_e46_1); alir_e46_r; })) || (({ int64_t alir_e47_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"do")))))))); int64_t alir_e47_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e47_r = (alir_e47_0  == alir_e47_1); alir_e47_r; })) || (({ int64_t alir_e48_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"double")))))))); int64_t alir_e48_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e48_r = (alir_e48_0  == alir_e48_1); alir_e48_r; }))))) {
alir_baris = 1376;
return ((((1LL))));
}
alir_baris = 1378;
if ((alir_baris = 1378, ((({ int64_t alir_e49_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"else")))))))); int64_t alir_e49_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e49_r = (alir_e49_0  == alir_e49_1); alir_e49_r; })) || (({ int64_t alir_e50_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"enum")))))))); int64_t alir_e50_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e50_r = (alir_e50_0  == alir_e50_1); alir_e50_r; })) || (({ int64_t alir_e51_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"extern")))))))); int64_t alir_e51_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e51_r = (alir_e51_0  == alir_e51_1); alir_e51_r; }))))) {
alir_baris = 1379;
return ((((1LL))));
}
alir_baris = 1381;
if ((alir_baris = 1381, ((({ int64_t alir_e52_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"float")))))))); int64_t alir_e52_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e52_r = (alir_e52_0  == alir_e52_1); alir_e52_r; })) || (({ int64_t alir_e53_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"for")))))))); int64_t alir_e53_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e53_r = (alir_e53_0  == alir_e53_1); alir_e53_r; })) || (({ int64_t alir_e54_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"goto")))))))); int64_t alir_e54_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e54_r = (alir_e54_0  == alir_e54_1); alir_e54_r; }))))) {
alir_baris = 1382;
return ((((1LL))));
}
alir_baris = 1384;
if ((alir_baris = 1384, ((({ int64_t alir_e55_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"if")))))))); int64_t alir_e55_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e55_r = (alir_e55_0  == alir_e55_1); alir_e55_r; })) || (({ int64_t alir_e56_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"inline")))))))); int64_t alir_e56_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e56_r = (alir_e56_0  == alir_e56_1); alir_e56_r; })) || (({ int64_t alir_e57_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"int")))))))); int64_t alir_e57_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e57_r = (alir_e57_0  == alir_e57_1); alir_e57_r; }))))) {
alir_baris = 1385;
return ((((1LL))));
}
alir_baris = 1387;
if ((alir_baris = 1387, ((({ int64_t alir_e58_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"long")))))))); int64_t alir_e58_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e58_r = (alir_e58_0  == alir_e58_1); alir_e58_r; })) || (({ int64_t alir_e59_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"register")))))))); int64_t alir_e59_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e59_r = (alir_e59_0  == alir_e59_1); alir_e59_r; })) || (({ int64_t alir_e60_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"restrict")))))))); int64_t alir_e60_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e60_r = (alir_e60_0  == alir_e60_1); alir_e60_r; }))))) {
alir_baris = 1388;
return ((((1LL))));
}
alir_baris = 1390;
if ((alir_baris = 1390, ((({ int64_t alir_e61_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"return")))))))); int64_t alir_e61_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e61_r = (alir_e61_0  == alir_e61_1); alir_e61_r; })) || (({ int64_t alir_e62_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"short")))))))); int64_t alir_e62_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e62_r = (alir_e62_0  == alir_e62_1); alir_e62_r; })) || (({ int64_t alir_e63_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"signed")))))))); int64_t alir_e63_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e63_r = (alir_e63_0  == alir_e63_1); alir_e63_r; }))))) {
alir_baris = 1391;
return ((((1LL))));
}
alir_baris = 1393;
if ((alir_baris = 1393, ((({ int64_t alir_e64_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"sizeof")))))))); int64_t alir_e64_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e64_r = (alir_e64_0  == alir_e64_1); alir_e64_r; })) || (({ int64_t alir_e65_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"static")))))))); int64_t alir_e65_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e65_r = (alir_e65_0  == alir_e65_1); alir_e65_r; })) || (({ int64_t alir_e66_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"struct")))))))); int64_t alir_e66_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e66_r = (alir_e66_0  == alir_e66_1); alir_e66_r; }))))) {
alir_baris = 1394;
return ((((1LL))));
}
alir_baris = 1396;
if ((alir_baris = 1396, ((({ int64_t alir_e67_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"switch")))))))); int64_t alir_e67_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e67_r = (alir_e67_0  == alir_e67_1); alir_e67_r; })) || (({ int64_t alir_e68_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"typedef")))))))); int64_t alir_e68_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e68_r = (alir_e68_0  == alir_e68_1); alir_e68_r; })) || (({ int64_t alir_e69_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"union")))))))); int64_t alir_e69_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e69_r = (alir_e69_0  == alir_e69_1); alir_e69_r; }))))) {
alir_baris = 1397;
return ((((1LL))));
}
alir_baris = 1399;
if ((alir_baris = 1399, ((({ int64_t alir_e70_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"unsigned")))))))); int64_t alir_e70_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e70_r = (alir_e70_0  == alir_e70_1); alir_e70_r; })) || (({ int64_t alir_e71_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"void")))))))); int64_t alir_e71_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e71_r = (alir_e71_0  == alir_e71_1); alir_e71_r; })) || (({ int64_t alir_e72_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"volatile")))))))); int64_t alir_e72_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e72_r = (alir_e72_0  == alir_e72_1); alir_e72_r; }))))) {
alir_baris = 1400;
return ((((1LL))));
}
alir_baris = 1402;
if ((alir_baris = 1402, ((({ int64_t alir_e73_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"while")))))))); int64_t alir_e73_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e73_r = (alir_e73_0  == alir_e73_1); alir_e73_r; })) || (({ int64_t alir_e74_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Bool")))))))); int64_t alir_e74_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e74_r = (alir_e74_0  == alir_e74_1); alir_e74_r; })) || (({ int64_t alir_e75_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Complex")))))))); int64_t alir_e75_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e75_r = (alir_e75_0  == alir_e75_1); alir_e75_r; }))))) {
alir_baris = 1403;
return ((((1LL))));
}
alir_baris = 1405;
if ((alir_baris = 1405, ((({ int64_t alir_e76_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Imaginary")))))))); int64_t alir_e76_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e76_r = (alir_e76_0  == alir_e76_1); alir_e76_r; })) || (({ int64_t alir_e77_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"main")))))))); int64_t alir_e77_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e77_r = (alir_e77_0  == alir_e77_1); alir_e77_r; })) || (({ int64_t alir_e78_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"printf")))))))); int64_t alir_e78_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e78_r = (alir_e78_0  == alir_e78_1); alir_e78_r; }))))) {
alir_baris = 1406;
return ((((1LL))));
}
alir_baris = 1408;
if ((alir_baris = 1408, ((({ int64_t alir_e79_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fprintf")))))))); int64_t alir_e79_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e79_r = (alir_e79_0  == alir_e79_1); alir_e79_r; })) || (({ int64_t alir_e80_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fopen")))))))); int64_t alir_e80_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e80_r = (alir_e80_0  == alir_e80_1); alir_e80_r; })) || (({ int64_t alir_e81_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fclose")))))))); int64_t alir_e81_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e81_r = (alir_e81_0  == alir_e81_1); alir_e81_r; }))))) {
alir_baris = 1409;
return ((((1LL))));
}
alir_baris = 1411;
if ((alir_baris = 1411, ((({ int64_t alir_e82_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fgetc")))))))); int64_t alir_e82_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e82_r = (alir_e82_0  == alir_e82_1); alir_e82_r; })) || (({ int64_t alir_e83_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fputc")))))))); int64_t alir_e83_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e83_r = (alir_e83_0  == alir_e83_1); alir_e83_r; })) || (({ int64_t alir_e84_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fputs")))))))); int64_t alir_e84_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e84_r = (alir_e84_0  == alir_e84_1); alir_e84_r; }))))) {
alir_baris = 1412;
return ((((1LL))));
}
alir_baris = 1414;
if ((alir_baris = 1414, ((({ int64_t alir_e85_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"strlen")))))))); int64_t alir_e85_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e85_r = (alir_e85_0  == alir_e85_1); alir_e85_r; })) || (({ int64_t alir_e86_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"exit")))))))); int64_t alir_e86_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e86_r = (alir_e86_0  == alir_e86_1); alir_e86_r; })) || (({ int64_t alir_e87_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"malloc")))))))); int64_t alir_e87_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e87_r = (alir_e87_0  == alir_e87_1); alir_e87_r; }))))) {
alir_baris = 1415;
return ((((1LL))));
}
alir_baris = 1417;
if ((alir_baris = 1417, ((({ int64_t alir_e88_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"free")))))))); int64_t alir_e88_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e88_r = (alir_e88_0  == alir_e88_1); alir_e88_r; })) || (({ int64_t alir_e89_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"NULL")))))))); int64_t alir_e89_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e89_r = (alir_e89_0  == alir_e89_1); alir_e89_r; }))))) {
alir_baris = 1418;
return ((((1LL))));
}
alir_baris = 1420;
return ((((0LL))));
    return 0;
}

int64_t u_bind_sym(int64_t u_idx, int64_t u_ty) {
    (void)u_idx;
    (void)u_ty;
alir_baris = 1424;
int64_t u_k = 0;
alir_baris = 1425;
int64_t u_done = 0;
alir_baris = 1426;
if ((alir_baris = 1426, ((({ int64_t alir_e90_0 = (int64_t)(intptr_t)((u_is_c_reserved_name(((((u_idx))))))); int64_t alir_e90_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e90_r = (alir_e90_0  == alir_e90_1); alir_e90_r; }))))) {
alir_baris = 1427;
(void)(((((u_tpos)))) = ((((u_idx)))));
alir_baris = 1428;
(void)(((((u_fail(((((((int64_t)(intptr_t)"name is reserved\n")))))))))));
}
alir_baris = 1430;
if ((alir_baris = 1430, ((((u_scope_depth) == (0LL)) && (({ int64_t alir_c91_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c91_1 = (0LL); (alir_c91_0  >= alir_c91_1); })))))) {
alir_baris = 1431;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
alir_baris = 1433;
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
alir_baris = 1434;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 1435;
while ((alir_baris = 1435, ((((u_k >= 0LL)) && ((u_done) == (0LL)))))) {
alir_baris = 1436;
if ((alir_baris = 1436, ((((u_sym_depth[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))]) != (u_scope_depth)))))) {
alir_baris = 1437;
(void)(((((u_done)))) = ((((1LL)))));
} else {
alir_baris = 1439;
if ((alir_baris = 1439, ((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1440;
(void)(((((u_fail(((((((int64_t)(intptr_t)"variable already declared in this scope\n")))))))))));
}
alir_baris = 1442;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
}
alir_baris = 1445;
if ((alir_baris = 1445, ((((u_sym_count >= 8192LL)))))) {
alir_baris = 1446;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many variables\n")))))))))));
}
alir_baris = 1448;
(void)(((((u_sym_tok[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))) = ((((u_idx)))));
alir_baris = 1449;
(void)(((((u_sym_ty[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_ty)/sizeof(u_sym_ty[0])))])))) = ((((u_ty)))));
alir_baris = 1450;
(void)(((((u_sym_depth[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))])))) = ((((u_scope_depth)))));
alir_baris = 1451;
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((0LL)))));
alir_baris = 1452;
(void)(((((u_sym_count)))) = ((((alir_addsub(u_sym_count, (int64_t)0, 1LL))))));
alir_baris = 1453;
return ((((0LL))));
    return 0;
}

int64_t u_enter_scope(void) {
alir_baris = 1457;
if ((alir_baris = 1457, ((((u_scope_depth >= 128LL)))))) {
alir_baris = 1458;
(void)(((((u_fail(((((((int64_t)(intptr_t)"block nesting too deep\n")))))))))));
}
alir_baris = 1460;
(void)(((((u_scope_depth)))) = ((((alir_addsub(u_scope_depth, (int64_t)0, 1LL))))));
alir_baris = 1461;
return ((((0LL))));
    return 0;
}

int64_t u_leave_scope(void) {
alir_baris = 1465;
while ((alir_baris = 1465, ((((u_sym_count > 0LL)) && ((u_sym_depth[alir_idx((int64_t)(((((alir_addsub(u_sym_count, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))]) == (u_scope_depth)))))) {
alir_baris = 1466;
(void)(((((u_sym_count)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
}
alir_baris = 1468;
(void)(((((u_scope_depth)))) = ((((alir_addsub(u_scope_depth, (int64_t)1, 1LL))))));
alir_baris = 1469;
return ((((0LL))));
    return 0;
}

int64_t u_fn_slot(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1473;
int64_t u_k = 0;
alir_baris = 1474;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1475;
while ((alir_baris = 1475, ((((u_k < u_fn_count)))))) {
alir_baris = 1476;
if ((alir_baris = 1476, ((((u_token_text_equal(((((u_fn_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_fn_tok)/sizeof(u_fn_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1477;
return ((((u_k))));
}
alir_baris = 1479;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1481;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_fn_register(int64_t u_name_idx, int64_t u_ret, int64_t u_np) {
    (void)u_name_idx;
    (void)u_ret;
    (void)u_np;
alir_baris = 1485;
int64_t u_k = 0;
alir_baris = 1486;
if ((alir_baris = 1486, ((({ int64_t alir_e92_0 = (int64_t)(intptr_t)((u_is_builtin_name(((((u_name_idx))))))); int64_t alir_e92_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e92_r = (alir_e92_0  == alir_e92_1); alir_e92_r; })) || (({ int64_t alir_e93_0 = (int64_t)(intptr_t)((u_is_c_reserved_name(((((u_name_idx))))))); int64_t alir_e93_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e93_r = (alir_e93_0  == alir_e93_1); alir_e93_r; }))))) {
alir_baris = 1487;
(void)(((((u_tpos)))) = ((((u_name_idx)))));
alir_baris = 1488;
(void)(((((u_fail(((((((int64_t)(intptr_t)"function name is reserved\n")))))))))));
}
alir_baris = 1490;
if ((alir_baris = 1490, (((({ int64_t alir_c94_0 = (u_fn_slot(((((u_name_idx)))))); int64_t alir_c94_1 = (0LL); (alir_c94_0  >= alir_c94_1); })))))) {
alir_baris = 1491;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: function already declared\n")))))))))));
}
alir_baris = 1493;
if ((alir_baris = 1493, ((((u_fn_count >= 512LL)))))) {
alir_baris = 1494;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many functions\n")))))))))));
}
alir_baris = 1496;
(void)(((((u_fn_tok[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_tok)/sizeof(u_fn_tok[0])))])))) = ((((u_name_idx)))));
alir_baris = 1497;
(void)(((((u_fn_ret[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))])))) = ((((u_ret)))));
alir_baris = 1498;
(void)(((((u_fn_np[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))) = ((((u_np)))));
alir_baris = 1499;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1500;
while ((alir_baris = 1500, ((((u_k < u_np)))))) {
alir_baris = 1501;
(void)(((((u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_fn_count, (int64_t)0, 16LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))])))) = ((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))])))));
alir_baris = 1502;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1504;
(void)(((((u_fn_ext[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_ext)/sizeof(u_fn_ext[0])))])))) = ((((u_sig_extern)))));
alir_baris = 1505;
(void)(((((u_fn_count)))) = ((((alir_addsub(u_fn_count, (int64_t)0, 1LL))))));
alir_baris = 1506;
return ((((0LL))));
    return 0;
}

int64_t u_need_int(int64_t u_what) {
    (void)u_what;
alir_baris = 1510;
if ((alir_baris = 1510, ((((u_last_type) != (1LL)))))) {
alir_baris = 1511;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1513;
return ((((0LL))));
    return 0;
}

int64_t u_need_teks(int64_t u_what) {
    (void)u_what;
alir_baris = 1517;
if ((alir_baris = 1517, ((((u_last_type) != (2LL)))))) {
alir_baris = 1518;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1520;
return ((((0LL))));
    return 0;
}

int64_t u_need_array(int64_t u_what) {
    (void)u_what;
alir_baris = 1524;
if ((alir_baris = 1524, ((((u_last_type) != (3LL)))))) {
alir_baris = 1525;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1527;
return ((((0LL))));
    return 0;
}

int64_t u_need_bool(int64_t u_what) {
    (void)u_what;
alir_baris = 1531;
if ((alir_baris = 1531, ((((u_last_type) != (4LL)))))) {
alir_baris = 1532;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1534;
return ((((0LL))));
    return 0;
}

int64_t u_need_ptr(int64_t u_what) {
    (void)u_what;
alir_baris = 1538;
if ((alir_baris = 1538, ((((u_last_type) != (5LL)))))) {
alir_baris = 1539;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1541;
return ((((0LL))));
    return 0;
}

int64_t u_need_daftar(int64_t u_what) {
    (void)u_what;
alir_baris = 1545;
if ((alir_baris = 1545, ((((u_last_type) != (6LL)))))) {
alir_baris = 1546;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1548;
return ((((0LL))));
    return 0;
}

int64_t u_need_cond(int64_t u_what) {
    (void)u_what;
alir_baris = 1552;
if ((alir_baris = 1552, ((((u_last_type) != (1LL)) && ((u_last_type) != (4LL)))))) {
alir_baris = 1553;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1555;
return ((((0LL))));
    return 0;
}

int64_t u_li_scan(int64_t u_p) {
    (void)u_p;
alir_baris = 1568;
int64_t u_neg = 0;
alir_baris = 1569;
int64_t u_v = 0;
alir_baris = 1570;
int64_t u_q = 0;
alir_baris = 1571;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 1572;
while ((alir_baris = 1572, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 1573;
(void)(((((u_neg)))) = ((((alir_addsub(1LL, (int64_t)1, u_neg))))));
alir_baris = 1574;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 1576;
if ((alir_baris = 1576, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 1577;
(void)(((((u_q)))) = ((((u_li_scan(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1578;
if ((alir_baris = 1578, ((((u_li_ok) == (0LL)))))) {
alir_baris = 1579;
return ((((u_q))));
}
alir_baris = 1581;
if ((alir_baris = 1581, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 1582;
(void)(((((u_li_ok)))) = ((((0LL)))));
alir_baris = 1583;
return ((((u_q))));
}
alir_baris = 1585;
(void)(((((u_p)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
alir_baris = 1586;
if ((alir_baris = 1586, ((((u_li_ok) == (2LL)))))) {
alir_baris = 1587;
return ((((u_p))));
}
alir_baris = 1589;
(void)(((((u_v)))) = ((((u_li_val)))));
} else if ((alir_baris = 1590, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)))))) {
alir_baris = 1591;
if ((alir_baris = 1591, ((((u_tmin[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 1592;
if ((alir_baris = 1592, ((((u_neg) == (0LL)))))) {
alir_baris = 1593;
(void)(((((u_li_ok)))) = ((((2LL)))));
alir_baris = 1594;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1596;
(void)(((((u_li_val)))) = ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))));
alir_baris = 1597;
(void)(((((u_li_ok)))) = ((((1LL)))));
alir_baris = 1598;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1600;
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 1601;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else {
alir_baris = 1603;
(void)(((((u_li_ok)))) = ((((0LL)))));
alir_baris = 1604;
return ((((u_p))));
}

alir_baris = 1606;
if ((alir_baris = 1606, ((((u_neg) == (1LL)))))) {
alir_baris = 1607;
if ((alir_baris = 1607, ((((u_v) == ((((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL)))))))))))) {
alir_baris = 1608;
(void)(((((u_li_ok)))) = ((((2LL)))));
alir_baris = 1609;
return ((((u_p))));
}
alir_baris = 1611;
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
alir_baris = 1613;
(void)(((((u_li_ok)))) = ((((1LL)))));
alir_baris = 1614;
(void)(((((u_li_val)))) = ((((u_v)))));
alir_baris = 1615;
return ((((u_p))));
    return 0;
}

int64_t u_cc_primary(int64_t u_p) {
    (void)u_p;
alir_baris = 1619;
int64_t u_neg = 0;
alir_baris = 1620;
int64_t u_v = 0;
alir_baris = 1621;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 1622;
if ((alir_baris = 1622, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 1623;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 1624;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 1626;
if ((alir_baris = 1626, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 1627;
(void)(((((u_p)))) = ((((u_cc_expr(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1628;
if ((alir_baris = 1628, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1629;
return ((((u_p))));
}
alir_baris = 1631;
if ((alir_baris = 1631, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 1632;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1633;
return ((((u_p))));
}
alir_baris = 1635;
if ((alir_baris = 1635, ((((u_neg) == (1LL)))))) {
alir_baris = 1636;
(void)(((((u_cc_val)))) = ((((alir_addsub(0LL, (int64_t)1, u_cc_val))))));
}
alir_baris = 1638;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1640;
if ((alir_baris = 1640, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL)))))) {
alir_baris = 1641;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1642;
return ((((u_p))));
}
alir_baris = 1644;
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 1645;
if ((alir_baris = 1645, ((((u_v < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_v > 1000000000LL)))))) {
alir_baris = 1646;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1647;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1649;
if ((alir_baris = 1649, ((((u_neg) == (1LL)))))) {
alir_baris = 1650;
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
alir_baris = 1652;
(void)(((((u_cc_val)))) = ((((u_v)))));
alir_baris = 1653;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
    return 0;
}

int64_t u_cc_expr(int64_t u_p) {
    (void)u_p;
alir_baris = 1657;
int64_t u_op = 0;
alir_baris = 1658;
int64_t u_sign = 0;
alir_baris = 1659;
int64_t u_sum = 0;
alir_baris = 1660;
int64_t u_term = 0;
alir_baris = 1661;
int64_t u_rhs = 0;
alir_baris = 1662;
int64_t u_done = 0;
alir_baris = 1663;
(void)(((((u_p)))) = ((((u_cc_primary(((((u_p))))))))));
alir_baris = 1664;
if ((alir_baris = 1664, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1665;
return ((((u_p))));
}
alir_baris = 1667;
(void)(((((u_term)))) = ((((u_cc_val)))));
alir_baris = 1668;
(void)(((((u_sum)))) = ((((0LL)))));
alir_baris = 1669;
(void)(((((u_sign)))) = ((((1LL)))));
alir_baris = 1670;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 1671;
while ((alir_baris = 1671, ((((u_done) == (0LL)))))) {
alir_baris = 1672;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 1673;
if ((alir_baris = 1673, ((((u_op) == (6LL)))))) {
alir_baris = 1674;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1675;
if ((alir_baris = 1675, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1676;
return ((((u_p))));
}
alir_baris = 1678;
(void)(((((u_rhs)))) = ((((u_cc_val)))));
alir_baris = 1679;
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)0, u_rhs))))));
alir_baris = 1680;
if ((alir_baris = 1680, ((((u_term < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_term > 1000000000LL)))))) {
alir_baris = 1681;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1682;
return ((((u_p))));
}
} else if ((alir_baris = 1684, ((((u_op) == (7LL)))))) {
alir_baris = 1685;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1686;
if ((alir_baris = 1686, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1687;
return ((((u_p))));
}
alir_baris = 1689;
(void)(((((u_rhs)))) = ((((u_cc_val)))));
alir_baris = 1690;
if ((alir_baris = 1690, ((((u_rhs) == (0LL)))))) {
alir_baris = 1691;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1692;
return ((((u_p))));
}
alir_baris = 1694;
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)1, u_rhs))))));
alir_baris = 1695;
if ((alir_baris = 1695, ((((u_term < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_term > 1000000000LL)))))) {
alir_baris = 1696;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1697;
return ((((u_p))));
}
} else if ((alir_baris = 1699, ((((u_op) == (8LL)))))) {
alir_baris = 1700;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1701;
if ((alir_baris = 1701, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1702;
return ((((u_p))));
}
alir_baris = 1704;
(void)(((((u_rhs)))) = ((((u_cc_val)))));
alir_baris = 1705;
if ((alir_baris = 1705, ((((u_rhs) == (0LL)))))) {
alir_baris = 1706;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1707;
return ((((u_p))));
}
alir_baris = 1709;
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)2, u_rhs))))));
} else if ((alir_baris = 1710, ((((u_op) == (4LL)))))) {
alir_baris = 1711;
(void)(((((u_sum)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
alir_baris = 1712;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1713;
if ((alir_baris = 1713, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1714;
return ((((u_p))));
}
alir_baris = 1716;
(void)(((((u_term)))) = ((((u_cc_val)))));
alir_baris = 1717;
(void)(((((u_sign)))) = ((((1LL)))));
} else if ((alir_baris = 1718, ((((u_op) == (5LL)))))) {
alir_baris = 1719;
(void)(((((u_sum)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
alir_baris = 1720;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1721;
if ((alir_baris = 1721, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1722;
return ((((u_p))));
}
alir_baris = 1724;
(void)(((((u_term)))) = ((((u_cc_val)))));
alir_baris = 1725;
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
alir_baris = 1727;
(void)(((((u_done)))) = ((((1LL)))));
}




}
alir_baris = 1730;
(void)(((((u_cc_val)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
alir_baris = 1731;
return ((((u_p))));
    return 0;
}

int64_t u_check_static_index(int64_t u_name_idx, int64_t u_size) {
    (void)u_name_idx;
    (void)u_size;
alir_baris = 1735;
int64_t u_p = 0;
alir_baris = 1736;
(void)(((((u_cc_index_hit)))) = ((((0LL)))));
alir_baris = 1737;
if ((alir_baris = 1737, ((((u_size < 0LL)))))) {
alir_baris = 1738;
return ((((0LL))));
}
alir_baris = 1740;
(void)(((((u_li_ok)))) = ((((0LL)))));
alir_baris = 1741;
(void)(((((u_li_val)))) = ((((0LL)))));
alir_baris = 1742;
(void)(((((u_p)))) = ((((u_li_scan(((((u_tpos))))))))));
alir_baris = 1743;
if ((alir_baris = 1743, ((((u_li_ok) != (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (23LL)))))) {
alir_baris = 1744;
if ((alir_baris = 1744, ((((u_li_ok) == (2LL))) || (((u_li_val < 0LL))) || (((u_li_val >= u_size)))))) {
alir_baris = 1745;
(void)(((((u_fail(((((((int64_t)(intptr_t)"constant array index out of range\n")))))))))));
}
alir_baris = 1747;
(void)(((((u_cc_index_hit)))) = ((((1LL)))));
alir_baris = 1748;
(void)(((((u_cc_index_val)))) = ((((u_li_val)))));
alir_baris = 1749;
return ((((0LL))));
}
alir_baris = 1751;
(void)(((((u_cc_ok)))) = ((((1LL)))));
alir_baris = 1752;
(void)(((((u_p)))) = ((((u_cc_expr(((((u_tpos))))))))));
alir_baris = 1753;
if ((alir_baris = 1753, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1754;
return ((((0LL))));
}
alir_baris = 1756;
if ((alir_baris = 1756, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (23LL)))))) {
alir_baris = 1757;
return ((((0LL))));
}
alir_baris = 1759;
if ((alir_baris = 1759, ((((u_cc_val < 0LL))) || (((u_cc_val >= u_size)))))) {
alir_baris = 1760;
(void)(((((u_fail(((((((int64_t)(intptr_t)"constant array index out of range\n")))))))))));
}
alir_baris = 1762;
(void)(((((u_cc_index_hit)))) = ((((1LL)))));
alir_baris = 1763;
(void)(((((u_cc_index_val)))) = ((((u_cc_val)))));
alir_baris = 1764;
return ((((0LL))));
    return 0;
}

int64_t u_rng_slot(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1768;
int64_t u_k = 0;
alir_baris = 1769;
if ((alir_baris = 1769, ((((u_scope_depth) == (0LL)) && (({ int64_t alir_c95_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c95_1 = (0LL); (alir_c95_0  >= alir_c95_1); })))))) {
alir_baris = 1770;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
alir_baris = 1772;
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
alir_baris = 1773;
while ((alir_baris = 1773, ((((u_k >= 0LL)))))) {
alir_baris = 1774;
if ((alir_baris = 1774, ((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1775;
return ((((u_k))));
}
alir_baris = 1777;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 1779;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_rng_clear(void) {
alir_baris = 1783;
int64_t u_k = 0;
alir_baris = 1784;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1785;
while ((alir_baris = 1785, ((((u_k < u_sym_count)))))) {
alir_baris = 1786;
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((0LL)))));
alir_baris = 1787;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1789;
return ((((0LL))));
    return 0;
}

int64_t u_rng_set(int64_t u_idx, int64_t u_value) {
    (void)u_idx;
    (void)u_value;
alir_baris = 1793;
int64_t u_s = 0;
alir_baris = 1794;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1795;
if ((alir_baris = 1795, ((((u_s >= 0LL)))))) {
alir_baris = 1796;
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((1LL)))));
alir_baris = 1797;
(void)(((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))) = ((((u_value)))));
}
alir_baris = 1799;
return ((((0LL))));
    return 0;
}

int64_t u_rng_unset(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1803;
int64_t u_s = 0;
alir_baris = 1804;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1805;
if ((alir_baris = 1805, ((((u_s >= 0LL)))))) {
alir_baris = 1806;
(void)(((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))])))) = ((((0LL)))));
}
alir_baris = 1808;
return ((((0LL))));
    return 0;
}

int64_t u_rng_get(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1812;
int64_t u_s = 0;
alir_baris = 1813;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1814;
if ((alir_baris = 1814, ((((u_s >= 0LL)) && ((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]) == (1LL)))))) {
alir_baris = 1815;
(void)(((((u_rng_last)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
alir_baris = 1816;
return ((((1LL))));
}
alir_baris = 1818;
return ((((0LL))));
    return 0;
}

int64_t u_rng_const_until(int64_t u_start, int64_t u_terminator) {
    (void)u_start;
    (void)u_terminator;
alir_baris = 1822;
int64_t u_p = 0;
alir_baris = 1823;
(void)(((((u_cc_ok)))) = ((((1LL)))));
alir_baris = 1824;
(void)(((((u_p)))) = ((((u_cc_expr(((((u_start))))))))));
alir_baris = 1825;
if ((alir_baris = 1825, ((((u_cc_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (u_terminator)))))) {
alir_baris = 1826;
(void)(((((u_rng_last)))) = ((((u_cc_val)))));
alir_baris = 1827;
return ((((1LL))));
}
alir_baris = 1829;
return ((((0LL))));
    return 0;
}

int64_t u_lp_drop(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1833;
int64_t u_s = 0;
alir_baris = 1834;
int64_t u_k = 0;
alir_baris = 1835;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1836;
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
alir_baris = 1837;
while ((alir_baris = 1837, ((((u_k >= 0LL)))))) {
alir_baris = 1838;
if ((alir_baris = 1838, ((((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s))) || (((u_lp_bound[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))]) == (u_s)))))) {
alir_baris = 1839;
(void)(((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))])))) = ((((0LL)))));
}
alir_baris = 1841;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 1843;
return ((((0LL))));
    return 0;
}

int64_t u_iv_edge(void) {
alir_baris = 1847;
if ((alir_baris = 1847, ((((u_iv_lo < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_iv_hi > 1000000000LL)))))) {
alir_baris = 1848;
(void)(((((u_iv_ok)))) = ((((0LL)))));
}
alir_baris = 1850;
return ((((0LL))));
    return 0;
}

int64_t u_iv_add(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 1854;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_alo, (int64_t)0, u_blo))))));
alir_baris = 1855;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_ahi, (int64_t)0, u_bhi))))));
alir_baris = 1856;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_sub(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 1860;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_alo, (int64_t)1, u_bhi))))));
alir_baris = 1861;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_ahi, (int64_t)1, u_blo))))));
alir_baris = 1862;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_mul(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 1866;
int64_t u_p1 = 0;
alir_baris = 1867;
int64_t u_p2 = 0;
alir_baris = 1868;
int64_t u_p3 = 0;
alir_baris = 1869;
int64_t u_p4 = 0;
alir_baris = 1870;
int64_t u_mn = 0;
alir_baris = 1871;
int64_t u_mx = 0;
alir_baris = 1872;
(void)(((((u_p1)))) = ((((alir_muldivmod(u_alo, (int64_t)0, u_blo))))));
alir_baris = 1873;
(void)(((((u_p2)))) = ((((alir_muldivmod(u_alo, (int64_t)0, u_bhi))))));
alir_baris = 1874;
(void)(((((u_p3)))) = ((((alir_muldivmod(u_ahi, (int64_t)0, u_blo))))));
alir_baris = 1875;
(void)(((((u_p4)))) = ((((alir_muldivmod(u_ahi, (int64_t)0, u_bhi))))));
alir_baris = 1876;
(void)(((((u_mn)))) = ((((u_p1)))));
alir_baris = 1877;
(void)(((((u_mx)))) = ((((u_p1)))));
alir_baris = 1878;
if ((alir_baris = 1878, ((((u_p2 < u_mn)))))) {
alir_baris = 1879;
(void)(((((u_mn)))) = ((((u_p2)))));
}
alir_baris = 1881;
if ((alir_baris = 1881, ((((u_p2 > u_mx)))))) {
alir_baris = 1882;
(void)(((((u_mx)))) = ((((u_p2)))));
}
alir_baris = 1884;
if ((alir_baris = 1884, ((((u_p3 < u_mn)))))) {
alir_baris = 1885;
(void)(((((u_mn)))) = ((((u_p3)))));
}
alir_baris = 1887;
if ((alir_baris = 1887, ((((u_p3 > u_mx)))))) {
alir_baris = 1888;
(void)(((((u_mx)))) = ((((u_p3)))));
}
alir_baris = 1890;
if ((alir_baris = 1890, ((((u_p4 < u_mn)))))) {
alir_baris = 1891;
(void)(((((u_mn)))) = ((((u_p4)))));
}
alir_baris = 1893;
if ((alir_baris = 1893, ((((u_p4 > u_mx)))))) {
alir_baris = 1894;
(void)(((((u_mx)))) = ((((u_p4)))));
}
alir_baris = 1896;
(void)(((((u_iv_lo)))) = ((((u_mn)))));
alir_baris = 1897;
(void)(((((u_iv_hi)))) = ((((u_mx)))));
alir_baris = 1898;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_div(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 1902;
if ((alir_baris = 1902, ((((u_blo) != (u_bhi))) || (((u_blo <= 0LL)))))) {
alir_baris = 1903;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 1904;
return ((((0LL))));
}
alir_baris = 1906;
(void)(((((u_iv_lo)))) = ((((alir_muldivmod(u_alo, (int64_t)1, u_blo))))));
alir_baris = 1907;
(void)(((((u_iv_hi)))) = ((((alir_muldivmod(u_ahi, (int64_t)1, u_bhi))))));
alir_baris = 1908;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_mod(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 1912;
int64_t u_c = 0;
alir_baris = 1913;
if ((alir_baris = 1913, ((((u_blo) != (u_bhi))) || (((u_blo <= 0LL)))))) {
alir_baris = 1914;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 1915;
return ((((0LL))));
}
alir_baris = 1917;
(void)(((((u_c)))) = ((((u_blo)))));
alir_baris = 1918;
if ((alir_baris = 1918, ((((u_c) == (1LL)))))) {
alir_baris = 1919;
(void)(((((u_iv_lo)))) = ((((0LL)))));
alir_baris = 1920;
(void)(((((u_iv_hi)))) = ((((0LL)))));
alir_baris = 1921;
return ((((0LL))));
}
alir_baris = 1923;
if ((alir_baris = 1923, ((((u_alo >= 0LL)))))) {
alir_baris = 1924;
(void)(((((u_iv_lo)))) = ((((0LL)))));
alir_baris = 1925;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_c, (int64_t)1, 1LL))))));
} else if ((alir_baris = 1926, ((((u_ahi <= 0LL)))))) {
alir_baris = 1927;
(void)(((((u_iv_lo)))) = ((((alir_addsub(0LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 1LL))))))))))));
alir_baris = 1928;
(void)(((((u_iv_hi)))) = ((((0LL)))));
} else {
alir_baris = 1930;
(void)(((((u_iv_lo)))) = ((((alir_addsub(0LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 1LL))))))))))));
alir_baris = 1931;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_c, (int64_t)1, 1LL))))));
}

alir_baris = 1933;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_ident(int64_t u_tok) {
    (void)u_tok;
alir_baris = 1937;
int64_t u_s = 0;
alir_baris = 1938;
int64_t u_k = 0;
alir_baris = 1939;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_tok))))))))));
alir_baris = 1940;
if ((alir_baris = 1940, ((((u_s < 0LL)))))) {
alir_baris = 1941;
return ((((0LL))));
}
alir_baris = 1943;
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
alir_baris = 1944;
while ((alir_baris = 1944, ((((u_k >= 0LL)))))) {
alir_baris = 1945;
if ((alir_baris = 1945, ((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]) == (1LL)) && ((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s)))))) {
alir_baris = 1946;
if ((alir_baris = 1946, ((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (1LL)))))) {
alir_baris = 1947;
if ((alir_baris = 1947, ((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL)))))) {
alir_baris = 1948;
(void)(((((u_iv_lo)))) = ((((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))));
} else {
alir_baris = 1950;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))], (int64_t)0, 1LL))))));
}
alir_baris = 1952;
(void)(((((u_iv_hi)))) = ((((u_lp_start[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))));
} else {
alir_baris = 1954;
(void)(((((u_iv_lo)))) = ((((u_lp_start[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))));
alir_baris = 1955;
if ((alir_baris = 1955, ((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL)))))) {
alir_baris = 1956;
(void)(((((u_iv_hi)))) = ((((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))));
} else {
alir_baris = 1958;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))], (int64_t)1, 1LL))))));
}
}
alir_baris = 1961;
(void)(((((u_iv_edge())))));
alir_baris = 1962;
if ((alir_baris = 1962, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 1963;
return ((((0LL))));
}
alir_baris = 1965;
return ((((1LL))));
}
alir_baris = 1967;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 1969;
if ((alir_baris = 1969, ((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]) == (1LL)))))) {
alir_baris = 1970;
(void)(((((u_iv_lo)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
alir_baris = 1971;
(void)(((((u_iv_hi)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
alir_baris = 1972;
(void)(((((u_iv_edge())))));
alir_baris = 1973;
if ((alir_baris = 1973, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 1974;
return ((((0LL))));
}
alir_baris = 1976;
return ((((1LL))));
}
alir_baris = 1978;
return ((((0LL))));
    return 0;
}

int64_t u_iv_primary(int64_t u_p) {
    (void)u_p;
alir_baris = 1982;
int64_t u_neg = 0;
alir_baris = 1983;
int64_t u_v = 0;
alir_baris = 1984;
int64_t u_lo = 0;
alir_baris = 1985;
int64_t u_hi = 0;
alir_baris = 1986;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 1987;
if ((alir_baris = 1987, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 1988;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 1989;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 1991;
if ((alir_baris = 1991, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 1992;
(void)(((((u_p)))) = ((((u_iv_expr(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1993;
if ((alir_baris = 1993, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 1994;
return ((((u_p))));
}
alir_baris = 1996;
if ((alir_baris = 1996, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 1997;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 1998;
return ((((u_p))));
}
alir_baris = 2000;
if ((alir_baris = 2000, ((((u_neg) == (1LL)))))) {
alir_baris = 2001;
(void)(((((u_lo)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_hi))))));
alir_baris = 2002;
(void)(((((u_hi)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_lo))))));
alir_baris = 2003;
(void)(((((u_iv_lo)))) = ((((u_lo)))));
alir_baris = 2004;
(void)(((((u_iv_hi)))) = ((((u_hi)))));
}
alir_baris = 2006;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2008;
if ((alir_baris = 2008, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)))))) {
alir_baris = 2009;
if ((alir_baris = 2009, ((({ int64_t alir_e96_0 = (int64_t)(intptr_t)((u_iv_ident(((((u_p))))))); int64_t alir_e96_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e96_r = (alir_e96_0  == alir_e96_1); alir_e96_r; }))))) {
alir_baris = 2010;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2011;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2013;
if ((alir_baris = 2013, ((((u_neg) == (1LL)))))) {
alir_baris = 2014;
(void)(((((u_lo)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_hi))))));
alir_baris = 2015;
(void)(((((u_hi)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_lo))))));
alir_baris = 2016;
(void)(((((u_iv_lo)))) = ((((u_lo)))));
alir_baris = 2017;
(void)(((((u_iv_hi)))) = ((((u_hi)))));
}
alir_baris = 2019;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2021;
if ((alir_baris = 2021, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL)))))) {
alir_baris = 2022;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2023;
return ((((u_p))));
}
alir_baris = 2025;
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 2026;
if ((alir_baris = 2026, ((((u_v < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_v > 1000000000LL)))))) {
alir_baris = 2027;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2028;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2030;
if ((alir_baris = 2030, ((((u_neg) == (1LL)))))) {
alir_baris = 2031;
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
alir_baris = 2033;
(void)(((((u_iv_lo)))) = ((((u_v)))));
alir_baris = 2034;
(void)(((((u_iv_hi)))) = ((((u_v)))));
alir_baris = 2035;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
    return 0;
}

int64_t u_iv_expr(int64_t u_p) {
    (void)u_p;
alir_baris = 2039;
int64_t u_op = 0;
alir_baris = 2040;
int64_t u_done = 0;
alir_baris = 2041;
int64_t u_sign = 0;
alir_baris = 2042;
int64_t u_tlo = 0;
alir_baris = 2043;
int64_t u_thi = 0;
alir_baris = 2044;
int64_t u_slo = 0;
alir_baris = 2045;
int64_t u_shi = 0;
alir_baris = 2046;
int64_t u_rlo = 0;
alir_baris = 2047;
int64_t u_rhi = 0;
alir_baris = 2048;
(void)(((((u_p)))) = ((((u_iv_primary(((((u_p))))))))));
alir_baris = 2049;
if ((alir_baris = 2049, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2050;
return ((((u_p))));
}
alir_baris = 2052;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2053;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
alir_baris = 2054;
(void)(((((u_slo)))) = ((((0LL)))));
alir_baris = 2055;
(void)(((((u_shi)))) = ((((0LL)))));
alir_baris = 2056;
(void)(((((u_sign)))) = ((((1LL)))));
alir_baris = 2057;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 2058;
while ((alir_baris = 2058, ((((u_done) == (0LL)))))) {
alir_baris = 2059;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2060;
if ((alir_baris = 2060, ((((u_op) == (6LL)))))) {
alir_baris = 2061;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2062;
if ((alir_baris = 2062, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2063;
return ((((u_p))));
}
alir_baris = 2065;
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
alir_baris = 2066;
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
alir_baris = 2067;
(void)(((((u_iv_mul(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
alir_baris = 2068;
if ((alir_baris = 2068, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2069;
return ((((u_p))));
}
alir_baris = 2071;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2072;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if ((alir_baris = 2073, ((((u_op) == (7LL)))))) {
alir_baris = 2074;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2075;
if ((alir_baris = 2075, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2076;
return ((((u_p))));
}
alir_baris = 2078;
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
alir_baris = 2079;
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
alir_baris = 2080;
(void)(((((u_iv_div(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
alir_baris = 2081;
if ((alir_baris = 2081, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2082;
return ((((u_p))));
}
alir_baris = 2084;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2085;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if ((alir_baris = 2086, ((((u_op) == (8LL)))))) {
alir_baris = 2087;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2088;
if ((alir_baris = 2088, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2089;
return ((((u_p))));
}
alir_baris = 2091;
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
alir_baris = 2092;
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
alir_baris = 2093;
(void)(((((u_iv_mod(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
alir_baris = 2094;
if ((alir_baris = 2094, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2095;
return ((((u_p))));
}
alir_baris = 2097;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2098;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if ((alir_baris = 2099, ((((u_op) == (4LL)))))) {
alir_baris = 2100;
if ((alir_baris = 2100, ((((u_sign) == (1LL)))))) {
alir_baris = 2101;
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
alir_baris = 2103;
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
alir_baris = 2105;
(void)(((((u_slo)))) = ((((u_iv_lo)))));
alir_baris = 2106;
(void)(((((u_shi)))) = ((((u_iv_hi)))));
alir_baris = 2107;
if ((alir_baris = 2107, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2108;
return ((((u_p))));
}
alir_baris = 2110;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2111;
if ((alir_baris = 2111, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2112;
return ((((u_p))));
}
alir_baris = 2114;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2115;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
alir_baris = 2116;
(void)(((((u_sign)))) = ((((1LL)))));
} else if ((alir_baris = 2117, ((((u_op) == (5LL)))))) {
alir_baris = 2118;
if ((alir_baris = 2118, ((((u_sign) == (1LL)))))) {
alir_baris = 2119;
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
alir_baris = 2121;
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
alir_baris = 2123;
(void)(((((u_slo)))) = ((((u_iv_lo)))));
alir_baris = 2124;
(void)(((((u_shi)))) = ((((u_iv_hi)))));
alir_baris = 2125;
if ((alir_baris = 2125, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2126;
return ((((u_p))));
}
alir_baris = 2128;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2129;
if ((alir_baris = 2129, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2130;
return ((((u_p))));
}
alir_baris = 2132;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2133;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
alir_baris = 2134;
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
alir_baris = 2136;
(void)(((((u_done)))) = ((((1LL)))));
}




}
alir_baris = 2139;
if ((alir_baris = 2139, ((((u_sign) == (1LL)))))) {
alir_baris = 2140;
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
alir_baris = 2142;
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
alir_baris = 2144;
return ((((u_p))));
    return 0;
}

int64_t u_iv_safe(int64_t u_start, int64_t u_size) {
    (void)u_start;
    (void)u_size;
alir_baris = 2148;
int64_t u_p = 0;
alir_baris = 2149;
(void)(((((u_iv_ok)))) = ((((1LL)))));
alir_baris = 2150;
(void)(((((u_p)))) = ((((u_iv_expr(((((u_start))))))))));
alir_baris = 2151;
if ((alir_baris = 2151, ((((u_iv_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (23LL)) && ((u_iv_lo >= 0LL)) && ((u_iv_hi < u_size)))))) {
alir_baris = 2152;
return ((((1LL))));
}
alir_baris = 2154;
return ((((0LL))));
    return 0;
}

int64_t u_body_open_after(int64_t u_p) {
    (void)u_p;
alir_baris = 2158;
int64_t u_d = 0;
alir_baris = 2159;
int64_t u_q = 0;
alir_baris = 2160;
(void)(((((u_d)))) = ((((0LL)))));
alir_baris = 2161;
(void)(((((u_q)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
alir_baris = 2162;
while ((alir_baris = 2162, ((((u_q < u_tcount)))))) {
alir_baris = 2163;
if ((alir_baris = 2163, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 2164;
(void)(((((u_d)))) = ((((alir_addsub(u_d, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2165, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2166;
(void)(((((u_d)))) = ((((alir_addsub(u_d, (int64_t)1, 1LL))))));
alir_baris = 2167;
if ((alir_baris = 2167, ((((u_d) == (0LL)))))) {
alir_baris = 2168;
return ((((alir_addsub(u_q, (int64_t)0, 1LL)))));
}
}

alir_baris = 2171;
(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
alir_baris = 2173;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_body_safe_for_tracking(int64_t u_open, int64_t u_v, int64_t u_b, int64_t u_desc) {
    (void)u_open;
    (void)u_v;
    (void)u_b;
    (void)u_desc;
alir_baris = 2182;
int64_t u_p = 0;
alir_baris = 2183;
int64_t u_q = 0;
alir_baris = 2184;
int64_t u_depth = 0;
alir_baris = 2185;
if ((alir_baris = 2185, ((((u_open < 0LL)))))) {
alir_baris = 2186;
return ((((0LL))));
}
alir_baris = 2188;
(void)(((((u_depth)))) = ((((1LL)))));
alir_baris = 2189;
(void)(((((u_p)))) = ((((alir_addsub(u_open, (int64_t)0, 1LL))))));
alir_baris = 2190;
while ((alir_baris = 2190, ((((u_depth > 0LL)) && ((u_p < u_tcount)))))) {
alir_baris = 2191;
if ((alir_baris = 2191, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 2192;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 2193;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2194, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 2195;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
alir_baris = 2196;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else {
alir_baris = 2198;
if ((alir_baris = 2198, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)))))) {
alir_baris = 2199;
if ((alir_baris = 2199, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 2200;
return ((((0LL))));
}
alir_baris = 2202;
(void)(((((u_q)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
alir_baris = 2203;
while ((alir_baris = 2203, ((((u_q < u_tcount)) && ((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2204;
(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
alir_baris = 2206;
if ((alir_baris = 2206, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)))))) {
alir_baris = 2207;
if ((alir_baris = 2207, ((({ int64_t alir_e97_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_v))))))); int64_t alir_e97_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e97_r = (alir_e97_0  == alir_e97_1); alir_e97_r; }))))) {
alir_baris = 2208;
if ((alir_baris = 2208, ((((u_q) != (alir_addsub(u_p, (int64_t)0, 1LL)))) || (((u_depth) != (1LL)))))) {
alir_baris = 2209;
return ((((0LL))));
}
alir_baris = 2211;
if ((alir_baris = 2211, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))) || (({ int64_t alir_e98_0 = (int64_t)(intptr_t)((u_token_text_equal(((((alir_addsub(u_p, (int64_t)0, 2LL))))), ((((u_v))))))); int64_t alir_e98_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e98_r = (alir_e98_0  == alir_e98_1); alir_e98_r; }))))) {
alir_baris = 2212;
return ((((0LL))));
}
alir_baris = 2214;
if ((alir_baris = 2214, ((((u_desc) == (1LL)))))) {
alir_baris = 2215;
if ((alir_baris = 2215, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (5LL)))))) {
alir_baris = 2216;
return ((((0LL))));
}
} else {
alir_baris = 2219;
if ((alir_baris = 2219, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (4LL)))))) {
alir_baris = 2220;
return ((((0LL))));
}
}
alir_baris = 2223;
if ((alir_baris = 2223, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))) || (((u_tval[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]) != (1LL))) || (((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 2224;
return ((((0LL))));
}
alir_baris = 2226;
if ((alir_baris = 2226, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 5LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)))))) {
alir_baris = 2227;
return ((((0LL))));
}
}
alir_baris = 2230;
if ((alir_baris = 2230, ((((u_b >= 0LL)) && ({ int64_t alir_e99_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_b))))))); int64_t alir_e99_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e99_r = (alir_e99_0  == alir_e99_1); alir_e99_r; }))))) {
alir_baris = 2231;
return ((((0LL))));
}
}
}
alir_baris = 2235;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}

}
alir_baris = 2238;
return ((((1LL))));
    return 0;
}

int64_t u_lp_enter(void) {
alir_baris = 2242;
int64_t u_v = 0;
alir_baris = 2243;
int64_t u_b = 0;
alir_baris = 2244;
int64_t u_limit = 0;
alir_baris = 2245;
int64_t u_start = 0;
alir_baris = 2246;
int64_t u_s = 0;
alir_baris = 2247;
int64_t u_bs = 0;
alir_baris = 2248;
int64_t u_desc = 0;
alir_baris = 2249;
int64_t u_open_tok = 0;
alir_baris = 2250;
if ((alir_baris = 2250, ((((u_lp_count >= 64LL)))))) {
alir_baris = 2251;
return ((((0LL))));
}
alir_baris = 2253;
(void)(((((u_v)))) = ((((alir_addsub(u_tpos, (int64_t)0, 2LL))))));
alir_baris = 2254;
if ((alir_baris = 2254, ((((u_tkind[alir_idx((int64_t)(((((u_v))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2255;
return ((((0LL))));
}
alir_baris = 2257;
if ((alir_baris = 2257, ((({ int64_t alir_e100_0 = (int64_t)(intptr_t)((u_lookup_sym(((((u_v))))))); int64_t alir_e100_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e100_r = (alir_e100_0  != alir_e100_1); alir_e100_r; }))))) {
alir_baris = 2258;
return ((((0LL))));
}
alir_baris = 2260;
if ((alir_baris = 2260, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (9LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (11LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (10LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (12LL)))))) {
alir_baris = 2261;
return ((((0LL))));
}
alir_baris = 2263;
(void)(((((u_desc)))) = ((((0LL)))));
alir_baris = 2264;
if ((alir_baris = 2264, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 2265;
(void)(((((u_desc)))) = ((((1LL)))));
}
alir_baris = 2267;
(void)(((((u_b)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2268;
if ((alir_baris = 2268, ((({ int64_t alir_e101_0 = (int64_t)(intptr_t)((u_rng_const_until(((((alir_addsub(u_v, (int64_t)0, 2LL))))), ((((19LL))))))); int64_t alir_e101_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e101_r = (alir_e101_0  == alir_e101_1); alir_e101_r; }))))) {
alir_baris = 2269;
(void)(((((u_limit)))) = ((((u_rng_last)))));
} else if ((alir_baris = 2270, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)) && ({ int64_t alir_e102_0 = (int64_t)(intptr_t)((u_rng_get(((((alir_addsub(u_v, (int64_t)0, 2LL)))))))); int64_t alir_e102_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e102_r = (alir_e102_0  == alir_e102_1); alir_e102_r; }))))) {
alir_baris = 2271;
(void)(((((u_limit)))) = ((((u_rng_last)))));
alir_baris = 2272;
(void)(((((u_b)))) = ((((alir_addsub(u_v, (int64_t)0, 2LL))))));
} else {
alir_baris = 2274;
return ((((0LL))));
}

alir_baris = 2276;
if ((alir_baris = 2276, ((((u_limit < 0LL)))))) {
alir_baris = 2277;
return ((((0LL))));
}
alir_baris = 2279;
if ((alir_baris = 2279, ((({ int64_t alir_e103_0 = (int64_t)(intptr_t)((u_rng_get(((((u_v))))))); int64_t alir_e103_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e103_r = (alir_e103_0  == alir_e103_1); alir_e103_r; }))))) {
alir_baris = 2280;
return ((((0LL))));
}
alir_baris = 2282;
(void)(((((u_start)))) = ((((u_rng_last)))));
alir_baris = 2283;
if ((alir_baris = 2283, ((((u_start < 0LL)))))) {
alir_baris = 2284;
return ((((0LL))));
}
alir_baris = 2286;
if ((alir_baris = 2286, ((((u_desc) == (1LL)))))) {
alir_baris = 2287;
if ((alir_baris = 2287, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL)))))) {
alir_baris = 2288;
if ((alir_baris = 2288, ((((u_start <= u_limit)))))) {
alir_baris = 2289;
return ((((0LL))));
}
} else {
alir_baris = 2292;
if ((alir_baris = 2292, ((((u_start < u_limit)))))) {
alir_baris = 2293;
return ((((0LL))));
}
}
} else if ((alir_baris = 2296, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL)))))) {
alir_baris = 2297;
if ((alir_baris = 2297, ((((u_start >= u_limit)))))) {
alir_baris = 2298;
return ((((0LL))));
}
} else {
alir_baris = 2301;
if ((alir_baris = 2301, ((((u_start > u_limit)))))) {
alir_baris = 2302;
return ((((0LL))));
}
}

alir_baris = 2305;
(void)(((((u_open_tok)))) = ((((u_body_open_after(((((u_tpos))))))))));
alir_baris = 2306;
if ((alir_baris = 2306, ((({ int64_t alir_e104_0 = (int64_t)(intptr_t)((u_body_safe_for_tracking(((((u_open_tok)))), ((((u_v)))), ((((u_b)))), ((((u_desc))))))); int64_t alir_e104_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e104_r = (alir_e104_0  == alir_e104_1); alir_e104_r; }))))) {
alir_baris = 2307;
return ((((0LL))));
}
alir_baris = 2309;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_v))))))))));
alir_baris = 2310;
(void)(((((u_bs)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2311;
if ((alir_baris = 2311, ((((u_b >= 0LL)))))) {
alir_baris = 2312;
(void)(((((u_bs)))) = ((((u_rng_slot(((((u_b))))))))));
}
alir_baris = 2314;
(void)(((((u_lp_slot[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))])))) = ((((u_s)))));
alir_baris = 2315;
(void)(((((u_lp_bound[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))])))) = ((((u_bs)))));
alir_baris = 2316;
(void)(((((u_lp_start[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))) = ((((u_start)))));
alir_baris = 2317;
(void)(((((u_lp_limit[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))) = ((((u_limit)))));
alir_baris = 2318;
(void)(((((u_lp_desc[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))])))) = ((((u_desc)))));
alir_baris = 2319;
if ((alir_baris = 2319, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 2320;
(void)(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))])))) = ((((1LL)))));
} else {
alir_baris = 2322;
(void)(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))])))) = ((((0LL)))));
}
alir_baris = 2324;
(void)(((((u_lp_on[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))])))) = ((((1LL)))));
alir_baris = 2325;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)0, 1LL))))));
alir_baris = 2326;
return ((((1LL))));
    return 0;
}

int64_t u_guard_take(int64_t u_p) {
    (void)u_p;
alir_baris = 2330;
int64_t u_op = 0;
alir_baris = 2331;
int64_t u_val = 0;
alir_baris = 2332;
if ((alir_baris = 2332, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2333;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2335;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2336;
if ((alir_baris = 2336, ((((u_op) != (9LL)) && ((u_op) != (10LL)) && ((u_op) != (11LL)) && ((u_op) != (12LL)))))) {
alir_baris = 2337;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2339;
if ((alir_baris = 2339, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL)))))) {
alir_baris = 2340;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2342;
(void)(((((u_val)))) = ((((u_tval[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 2343;
if ((alir_baris = 2343, ((((u_val < 0LL))) || (((u_val > 1000000000LL)))))) {
alir_baris = 2344;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2346;
if ((alir_baris = 2346, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (15LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 2347;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2349;
if ((alir_baris = 2349, ((((u_gd_any) == (0LL)))))) {
alir_baris = 2350;
(void)(((((u_gd_any)))) = ((((1LL)))));
alir_baris = 2351;
(void)(((((u_gd_tok)))) = ((((u_p)))));
alir_baris = 2352;
(void)(((((u_gd_lo)))) = ((((alir_addsub(0LL, (int64_t)1, 1000000000LL))))));
alir_baris = 2353;
(void)(((((u_gd_hi)))) = ((((1000000000LL)))));
} else if ((alir_baris = 2354, ((({ int64_t alir_e105_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_gd_tok))))))); int64_t alir_e105_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e105_r = (alir_e105_0  == alir_e105_1); alir_e105_r; }))))) {
alir_baris = 2355;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}

alir_baris = 2357;
if ((alir_baris = 2357, ((((u_op) == (9LL)))))) {
alir_baris = 2358;
if ((alir_baris = 2358, ((((alir_addsub(u_val, (int64_t)1, 1LL) < u_gd_hi)))))) {
alir_baris = 2359;
(void)(((((u_gd_hi)))) = ((((alir_addsub(u_val, (int64_t)1, 1LL))))));
}
} else if ((alir_baris = 2361, ((((u_op) == (11LL)))))) {
alir_baris = 2362;
if ((alir_baris = 2362, ((((u_val < u_gd_hi)))))) {
alir_baris = 2363;
(void)(((((u_gd_hi)))) = ((((u_val)))));
}
} else if ((alir_baris = 2365, ((((u_op) == (10LL)))))) {
alir_baris = 2366;
if ((alir_baris = 2366, ((((alir_addsub(u_val, (int64_t)0, 1LL) > u_gd_lo)))))) {
alir_baris = 2367;
(void)(((((u_gd_lo)))) = ((((alir_addsub(u_val, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 2369, ((((u_val > u_gd_lo)))))) {
alir_baris = 2370;
(void)(((((u_gd_lo)))) = ((((u_val)))));
}



alir_baris = 2372;
return ((((alir_addsub(u_p, (int64_t)0, 3LL)))));
    return 0;
}

int64_t u_cond_has_top_or(int64_t u_start) {
    (void)u_start;
alir_baris = 2376;
int64_t u_q = 0;
alir_baris = 2377;
int64_t u_depth = 0;
alir_baris = 2378;
(void)(((((u_q)))) = ((((u_start)))));
alir_baris = 2379;
(void)(((((u_depth)))) = ((((1LL)))));
alir_baris = 2380;
while ((alir_baris = 2380, ((((u_q < u_tcount)) && ((u_depth > 0LL)))))) {
alir_baris = 2381;
if ((alir_baris = 2381, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 2382;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2383, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2384;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
alir_baris = 2385;
if ((alir_baris = 2385, ((((u_depth) == (0LL)))))) {
alir_baris = 2386;
return ((((0LL))));
}
} else if ((alir_baris = 2388, ((((u_depth) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (16LL)))))) {
alir_baris = 2389;
return ((((1LL))));
}


alir_baris = 2391;
(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
alir_baris = 2393;
return ((((1LL))));
    return 0;
}

int64_t u_lp_guard_push(void) {
alir_baris = 2397;
int64_t u_p = 0;
alir_baris = 2398;
int64_t u_n = 0;
alir_baris = 2399;
(void)(((((u_p)))) = ((((alir_addsub(u_tpos, (int64_t)0, 2LL))))));
alir_baris = 2400;
(void)(((((u_gd_any)))) = ((((0LL)))));
alir_baris = 2401;
(void)(((((u_gd_tok)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2402;
(void)(((((u_gd_lo)))) = ((((0LL)))));
alir_baris = 2403;
(void)(((((u_gd_hi)))) = ((((0LL)))));
alir_baris = 2404;
(void)(((((u_n)))) = ((((u_guard_take(((((u_p))))))))));
alir_baris = 2405;
if ((alir_baris = 2405, ((((u_n >= 0LL)))))) {
alir_baris = 2406;
(void)(((((u_p)))) = ((((u_n)))));
alir_baris = 2407;
if ((alir_baris = 2407, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 2408;
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2409;
if ((alir_baris = 2409, ((((u_n >= 0LL)))))) {
alir_baris = 2410;
(void)(((((u_p)))) = ((((u_n)))));
alir_baris = 2411;
if ((alir_baris = 2411, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 2412;
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2413;
if ((alir_baris = 2413, ((((u_n >= 0LL)))))) {
alir_baris = 2414;
(void)(((((u_p)))) = ((((u_n)))));
alir_baris = 2415;
if ((alir_baris = 2415, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 2416;
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
}
}
}
}
}
}
alir_baris = 2423;
if ((alir_baris = 2423, ((({ int64_t alir_e106_0 = (int64_t)(intptr_t)((u_cond_has_top_or(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))))); int64_t alir_e106_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e106_r = (alir_e106_0  == alir_e106_1); alir_e106_r; }))))) {
alir_baris = 2424;
return ((((0LL))));
}
alir_baris = 2426;
if ((alir_baris = 2426, ((((u_gd_any) == (1LL)) && ((u_gd_lo >= 0LL)) && ((u_gd_hi >= u_gd_lo)) && ((u_gd_hi <= 1000000000LL)) && ((u_lp_count < 64LL)))))) {
alir_baris = 2427;
(void)(((((u_lp_slot[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))])))) = ((((u_rng_slot(((((u_gd_tok))))))))));
alir_baris = 2428;
(void)(((((u_lp_bound[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))])))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2429;
(void)(((((u_lp_start[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))) = ((((u_gd_lo)))));
alir_baris = 2430;
(void)(((((u_lp_limit[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))) = ((((u_gd_hi)))));
alir_baris = 2431;
(void)(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))])))) = ((((1LL)))));
alir_baris = 2432;
(void)(((((u_lp_desc[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))])))) = ((((0LL)))));
alir_baris = 2433;
(void)(((((u_lp_on[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))])))) = ((((1LL)))));
alir_baris = 2434;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)0, 1LL))))));
alir_baris = 2435;
return ((((1LL))));
}
alir_baris = 2437;
return ((((0LL))));
    return 0;
}

int64_t u_advance(void) {
alir_baris = 2441;
int64_t u_k = 0;
alir_baris = 2442;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2443;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 2444;
return ((((u_k))));
    return 0;
}

int64_t u_expect(int64_t u_kind) {
    (void)u_kind;
alir_baris = 2448;
if ((alir_baris = 2448, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (u_kind)))))) {
alir_baris = 2449;
(void)(((((u_fail(((((((int64_t)(intptr_t)"syntax error\n")))))))))));
}
alir_baris = 2451;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 2452;
return ((((0LL))));
    return 0;
}

int64_t u_scan_call(int64_t u_start) {
    (void)u_start;
alir_baris = 2456;
int64_t u_p = 0;
alir_baris = 2457;
int64_t u_depth = 0;
alir_baris = 2458;
int64_t u_argc = 0;
alir_baris = 2459;
int64_t u_arg_start = 0;
alir_baris = 2460;
int64_t u_k = 0;
alir_baris = 2461;
int64_t u_done = 0;
alir_baris = 2462;
(void)(((((u_scan_argc)))) = ((((0LL)))));
alir_baris = 2463;
(void)(((((u_scan_any)))) = ((((0LL)))));
alir_baris = 2464;
if ((alir_baris = 2464, ((((u_tkind[alir_idx((int64_t)(((((u_start))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2465;
return ((((0LL))));
}
alir_baris = 2467;
(void)(((((u_p)))) = ((((u_start)))));
alir_baris = 2468;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 2469;
(void)(((((u_argc)))) = ((((0LL)))));
alir_baris = 2470;
(void)(((((u_arg_start)))) = ((((u_start)))));
alir_baris = 2471;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 2472;
while ((alir_baris = 2472, ((((u_done) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 2473;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2474;
if ((alir_baris = 2474, ((((u_k) == (18LL))) || (((u_k) == (22LL))) || (((u_k) == (20LL)))))) {
alir_baris = 2475;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2476, ((((u_k) == (23LL))) || (((u_k) == (21LL)))))) {
alir_baris = 2477;
if ((alir_baris = 2477, ((((u_depth > 0LL)))))) {
alir_baris = 2478;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
} else {
alir_baris = 2480;
(void)(((((u_done)))) = ((((1LL)))));
alir_baris = 2481;
(void)(((((u_argc)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
} else if ((alir_baris = 2483, ((((u_k) == (19LL)))))) {
alir_baris = 2484;
if ((alir_baris = 2484, ((((u_depth) == (0LL)))))) {
alir_baris = 2485;
if ((alir_baris = 2485, ((((u_argc < 64LL)))))) {
alir_baris = 2486;
(void)(((((u_scan_s[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))])))) = ((((u_arg_start)))));
alir_baris = 2487;
(void)(((((u_scan_e[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))])))) = ((((u_p)))));
alir_baris = 2488;
if ((alir_baris = 2488, ((({ int64_t alir_e107_0 = (int64_t)(intptr_t)((u_span_has_call(((((u_arg_start)))), ((((u_p))))))); int64_t alir_e107_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e107_r = (alir_e107_0  == alir_e107_1); alir_e107_r; }))))) {
alir_baris = 2489;
(void)(((((u_scan_any)))) = ((((1LL)))));
}
}
alir_baris = 2492;
(void)(((((u_argc)))) = ((((alir_addsub(u_argc, (int64_t)0, 1LL))))));
alir_baris = 2493;
(void)(((((u_done)))) = ((((1LL)))));
} else {
alir_baris = 2495;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
} else if ((alir_baris = 2497, ((((u_k) == (24LL)) && ((u_depth) == (0LL)))))) {
alir_baris = 2498;
if ((alir_baris = 2498, ((((u_argc < 64LL)))))) {
alir_baris = 2499;
(void)(((((u_scan_s[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))])))) = ((((u_arg_start)))));
alir_baris = 2500;
(void)(((((u_scan_e[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))])))) = ((((u_p)))));
alir_baris = 2501;
if ((alir_baris = 2501, ((({ int64_t alir_e108_0 = (int64_t)(intptr_t)((u_span_has_call(((((u_arg_start)))), ((((u_p))))))); int64_t alir_e108_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e108_r = (alir_e108_0  == alir_e108_1); alir_e108_r; }))))) {
alir_baris = 2502;
(void)(((((u_scan_any)))) = ((((1LL)))));
}
}
alir_baris = 2505;
(void)(((((u_argc)))) = ((((alir_addsub(u_argc, (int64_t)0, 1LL))))));
alir_baris = 2506;
(void)(((((u_arg_start)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}



alir_baris = 2508;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 2510;
if ((alir_baris = 2510, ((((u_done) == (0LL))) || (((u_argc > 64LL)))))) {
alir_baris = 2511;
(void)(((((u_scan_argc)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2512;
return ((((0LL))));
}
alir_baris = 2514;
(void)(((((u_scan_argc)))) = ((((u_argc)))));
alir_baris = 2515;
return ((((0LL))));
    return 0;
}

int64_t u_emit_call(int64_t u_idx) {
    (void)u_idx;
alir_baris = 2519;
int64_t u_start = 0;
alir_baris = 2520;
int64_t u_argc = 0;
alir_baris = 2521;
int64_t u_base = 0;
alir_baris = 2522;
int64_t u_i = 0;
alir_baris = 2523;
int64_t u_tid = 0;
alir_baris = 2524;
int64_t u_entry_top = 0;
alir_baris = 2525;
int64_t u_ty = 0;
alir_baris = 2526;
int64_t u_expr_base = 0;
alir_baris = 2527;
int64_t u_expr_len = 0;
alir_baris = 2528;
int64_t u_expr_name = 0;
alir_baris = 2529;
int64_t u_expr_end = 0;
alir_baris = 2530;
(void)(((((u_start)))) = ((((u_tpos)))));
alir_baris = 2531;
(void)(((((u_scan_call(((((u_start))))))))));
alir_baris = 2532;
(void)(((((u_argc)))) = ((((u_scan_argc)))));
alir_baris = 2533;
if ((alir_baris = 2533, ((((u_argc < 2LL))) || (((u_scan_any) == (0LL)))))) {
alir_baris = 2534;
return ((((u_emit_call_body(((((u_idx)))))))));
}
alir_baris = 2536;
(void)(((((u_base)))) = ((((u_arg_sp)))));
alir_baris = 2537;
if ((alir_baris = 2537, ((((alir_addsub(u_base, (int64_t)0, u_argc) > 8192LL)))))) {
alir_baris = 2538;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
alir_baris = 2540;
(void)(((((u_arg_sp)))) = ((((alir_addsub(u_base, (int64_t)0, u_argc))))));
alir_baris = 2541;
(void)(((((u_tid)))) = ((((u_seq_id)))));
alir_baris = 2542;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 2543;
if ((alir_baris = 2543, (((({ int64_t alir_c109_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c109_1 = (0LL); (alir_c109_0  >= alir_c109_1); })))))) {
alir_baris = 2544;
(void)(((((u_rng_clear())))));
alir_baris = 2545;
(void)(((((u_lp_count)))) = ((((0LL)))));
}
alir_baris = 2547;
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
alir_baris = 2548;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 2549;
while ((alir_baris = 2549, ((((u_i < u_argc)))))) {
alir_baris = 2550;
(void)(((((u_arg_spos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))])))) = ((((u_scan_s[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))])))));
alir_baris = 2551;
(void)(((((u_arg_epos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))])))) = ((((u_scan_e[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))])))));
alir_baris = 2552;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 2554;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ ")))))))))));
alir_baris = 2555;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 2556;
while ((alir_baris = 2556, ((((u_i < u_argc)))))) {
alir_baris = 2557;
(void)(((((u_tpos)))) = ((((u_arg_spos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))])))));
alir_baris = 2558;
(void)(((((u_cap_push())))));
alir_baris = 2559;
(void)(((((u_emit_expr())))));
alir_baris = 2560;
(void)(((((u_cap_pop())))));
alir_baris = 2561;
(void)(((((u_ty)))) = ((((u_last_type)))));
alir_baris = 2562;
(void)(((((u_expr_base)))) = ((((u_cap_last_base)))));
alir_baris = 2563;
(void)(((((u_expr_len)))) = ((((u_cap_last_len)))));
alir_baris = 2564;
(void)(((((u_expr_name)))) = ((((u_last_expr_name)))));
alir_baris = 2565;
(void)(((((u_expr_end)))) = ((((u_tpos)))));
alir_baris = 2566;
if ((alir_baris = 2566, ((({ int64_t alir_e110_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e110_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e110_r = (alir_e110_0  == alir_e110_1); alir_e110_r; }))))) {
alir_baris = 2567;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 2568;
(void)(((((u_outs(((((((int64_t)(intptr_t)" alir_q")))))))))));
alir_baris = 2569;
(void)(((((u_outnum(((((u_tid))))))))));
alir_baris = 2570;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 2571;
(void)(((((u_outnum(((((u_i))))))))));
alir_baris = 2572;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 2573;
(void)(((((u_cap_emit(((((u_expr_base)))), ((((u_expr_len))))))))));
alir_baris = 2574;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; ")))))))))));
}
alir_baris = 2576;
(void)(((((u_arg_base[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_base)/sizeof(u_arg_base[0])))])))) = ((((u_expr_base)))));
alir_baris = 2577;
(void)(((((u_arg_len[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_len)/sizeof(u_arg_len[0])))])))) = ((((u_expr_len)))));
alir_baris = 2578;
(void)(((((u_arg_ty[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))])))) = ((((u_ty)))));
alir_baris = 2579;
(void)(((((u_arg_name[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_name)/sizeof(u_arg_name[0])))])))) = ((((u_expr_name)))));
alir_baris = 2580;
(void)(((((u_arg_epos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))])))) = ((((u_expr_end)))));
alir_baris = 2581;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 2582;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 2584;
(void)(((((u_replay_base)))) = ((((u_base)))));
alir_baris = 2585;
(void)(((((u_replay_count)))) = ((((u_argc)))));
alir_baris = 2586;
(void)(((((u_replay_id)))) = ((((u_tid)))));
alir_baris = 2587;
(void)(((((u_replay_active)))) = ((((1LL)))));
alir_baris = 2588;
(void)(((((u_tpos)))) = ((((u_start)))));
alir_baris = 2589;
(void)(((((u_emit_call_body(((((u_idx))))))))));
alir_baris = 2590;
(void)(((((u_replay_active)))) = ((((0LL)))));
alir_baris = 2591;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
alir_baris = 2592;
(void)(((((u_arg_sp)))) = ((((u_base)))));
alir_baris = 2593;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 2594;
return ((((0LL))));
    return 0;
}

int64_t u_emit_call_body(int64_t u_idx) {
    (void)u_idx;
alir_baris = 2598;
int64_t u_arr_name = 0;
alir_baris = 2599;
int64_t u_slot = 0;
alir_baris = 2600;
int64_t u_argn = 0;
alir_baris = 2601;
if ((alir_baris = 2601, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak")))))))))))) {
alir_baris = 2602;
(void)(((((u_outs(((((((int64_t)(intptr_t)"printf(\"%lld\\n\", (long long)(")))))))))));
alir_baris = 2603;
(void)(((((u_emit_expr())))));
alir_baris = 2604;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"cetak expects int\n")))))))))));
alir_baris = 2605;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2606;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2607;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2608;
return ((((0LL))));
}
alir_baris = 2610;
if ((alir_baris = 2610, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak_teks")))))))))))) {
alir_baris = 2611;
(void)(((((u_outs(((((((int64_t)(intptr_t)"printf(\"%s\\n\", alir_teks_check((const char *)(intptr_t)(")))))))))));
alir_baris = 2612;
(void)(((((u_emit_expr())))));
alir_baris = 2613;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"cetak_teks expects teks\n")))))))))));
alir_baris = 2614;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2615;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"cetak_teks\"))")))))))))));
alir_baris = 2616;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2617;
return ((((0LL))));
}
alir_baris = 2619;
if ((alir_baris = 2619, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_teks")))))))))))) {
alir_baris = 2620;
(void)(((((u_outs(((((((int64_t)(intptr_t)"fputs(alir_teks_check((const char *)(intptr_t)(")))))))))));
alir_baris = 2621;
(void)(((((u_emit_expr())))));
alir_baris = 2622;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"tulis_teks expects teks\n")))))))))));
alir_baris = 2623;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2624;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"tulis_teks\"), stdout)")))))))))));
alir_baris = 2625;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2626;
return ((((0LL))));
}
alir_baris = 2628;
if ((alir_baris = 2628, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat")))))))))))) {
alir_baris = 2629;
(void)(((((u_outs(((((((int64_t)(intptr_t)"fputs(alir_teks_check((const char *)(intptr_t)(")))))))))));
alir_baris = 2630;
(void)(((((u_emit_expr())))));
alir_baris = 2631;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"tulis_galat expects teks\n")))))))))));
alir_baris = 2632;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2633;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"tulis_galat\"), stderr)")))))))))));
alir_baris = 2634;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2635;
return ((((0LL))));
}
alir_baris = 2637;
if ((alir_baris = 2637, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat_int")))))))))))) {
alir_baris = 2638;
(void)(((((u_outs(((((((int64_t)(intptr_t)"fprintf(stderr, \"%lld\", (long long)(")))))))))));
alir_baris = 2639;
(void)(((((u_emit_expr())))));
alir_baris = 2640;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_galat_int expects int\n")))))))))));
alir_baris = 2641;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2642;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2643;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2644;
return ((((0LL))));
}
alir_baris = 2646;
if ((alir_baris = 2646, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_byte")))))))))))) {
alir_baris = 2647;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_tulis_byte((int64_t)(")))))))))));
alir_baris = 2648;
(void)(((((u_emit_expr())))));
alir_baris = 2649;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_byte expects int\n")))))))))));
alir_baris = 2650;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2651;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2652;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2653;
return ((((0LL))));
}
alir_baris = 2655;
if ((alir_baris = 2655, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"panjang")))))))))))) {
alir_baris = 2656;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_panjang((const char *)(intptr_t)(")))))))))));
alir_baris = 2657;
(void)(((((u_emit_expr())))));
alir_baris = 2658;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"panjang expects teks\n")))))))))));
alir_baris = 2659;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2660;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2661;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2662;
return ((((0LL))));
}
alir_baris = 2664;
if ((alir_baris = 2664, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"byte_teks")))))))))))) {
alir_baris = 2665;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_byte_teks((const char *)(intptr_t)(")))))))))));
alir_baris = 2666;
(void)(((((u_emit_expr())))));
alir_baris = 2667;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"byte_teks expects teks\n")))))))))));
alir_baris = 2668;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2669;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
alir_baris = 2670;
(void)(((((u_emit_expr())))));
alir_baris = 2671;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"byte_teks index must be int\n")))))))))));
alir_baris = 2672;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2673;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2674;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2675;
return ((((0LL))));
}
alir_baris = 2677;
if ((alir_baris = 2677, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_eq")))))))))))) {
alir_baris = 2678;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)(")))))))))));
alir_baris = 2679;
(void)(((((u_emit_expr())))));
alir_baris = 2680;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_eq expects teks\n")))))))))));
alir_baris = 2681;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2682;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
alir_baris = 2683;
(void)(((((u_emit_expr())))));
alir_baris = 2684;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_eq expects teks\n")))))))))));
alir_baris = 2685;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2686;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2687;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 2688;
return ((((0LL))));
}
alir_baris = 2690;
if ((alir_baris = 2690, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"keluar")))))))))))) {
alir_baris = 2691;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_keluar((int64_t)(")))))))))));
alir_baris = 2692;
(void)(((((u_emit_expr())))));
alir_baris = 2693;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"keluar expects int\n")))))))))));
alir_baris = 2694;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2695;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2696;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2697;
return ((((0LL))));
}
alir_baris = 2699;
if ((alir_baris = 2699, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alokasi_teks")))))))))))) {
alir_baris = 2700;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_alokasi_teks((int64_t)(")))))))))));
alir_baris = 2701;
(void)(((((u_emit_expr())))));
alir_baris = 2702;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"alokasi_teks expects int\n")))))))))));
alir_baris = 2703;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2704;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2705;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2706;
return ((((0LL))));
}
alir_baris = 2708;
if ((alir_baris = 2708, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_salin")))))))))))) {
alir_baris = 2709;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_salin((const char *)(intptr_t)(")))))))))));
alir_baris = 2710;
(void)(((((u_emit_expr())))));
alir_baris = 2711;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_salin expects teks\n")))))))))));
alir_baris = 2712;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2713;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2714;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2715;
return ((((0LL))));
}
alir_baris = 2717;
if ((alir_baris = 2717, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_gabung")))))))))))) {
alir_baris = 2718;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_gabung((const char *)(intptr_t)(")))))))))));
alir_baris = 2719;
(void)(((((u_emit_expr())))));
alir_baris = 2720;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_gabung expects teks\n")))))))))));
alir_baris = 2721;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2722;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
alir_baris = 2723;
(void)(((((u_emit_expr())))));
alir_baris = 2724;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_gabung expects teks\n")))))))))));
alir_baris = 2725;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2726;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2727;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2728;
return ((((0LL))));
}
alir_baris = 2730;
if ((alir_baris = 2730, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas_teks")))))))))))) {
alir_baris = 2731;
if ((alir_baris = 2731, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2732;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas_teks needs a text variable\n")))))))))));
}
alir_baris = 2734;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_bebas_teks(&(")))))))))));
alir_baris = 2735;
(void)(((((u_emit_expr())))));
alir_baris = 2736;
if ((alir_baris = 2736, ((((u_last_expr_name < 0LL)))))) {
alir_baris = 2737;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas_teks needs a text variable\n")))))))))));
}
alir_baris = 2739;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"bebas_teks expects teks\n")))))))))));
alir_baris = 2740;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2741;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2742;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2743;
return ((((0LL))));
}
alir_baris = 2745;
if ((alir_baris = 2745, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alok")))))))))))) {
alir_baris = 2746;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_alok((int64_t)(")))))))))));
alir_baris = 2747;
(void)(((((u_emit_expr())))));
alir_baris = 2748;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"alok expects int\n")))))))))));
alir_baris = 2749;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2750;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2751;
(void)(((((u_last_type)))) = ((((5LL)))));
alir_baris = 2752;
return ((((0LL))));
}
alir_baris = 2754;
if ((alir_baris = 2754, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas")))))))))))) {
alir_baris = 2755;
if ((alir_baris = 2755, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2756;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas needs a pointer variable\n")))))))))));
}
alir_baris = 2758;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_bebas(&(")))))))))));
alir_baris = 2759;
(void)(((((u_emit_expr())))));
alir_baris = 2760;
if ((alir_baris = 2760, ((((u_last_expr_name < 0LL)))))) {
alir_baris = 2761;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas needs a pointer variable\n")))))))))));
}
alir_baris = 2763;
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"bebas expects ptr\n")))))))))));
alir_baris = 2764;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2765;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2766;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2767;
return ((((0LL))));
}
alir_baris = 2769;
if ((alir_baris = 2769, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_set")))))))))))) {
alir_baris = 2770;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ptr_set(")))))))))));
alir_baris = 2771;
(void)(((((u_emit_expr())))));
alir_baris = 2772;
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"ptr_set expects ptr\n")))))))))));
alir_baris = 2773;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2774;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2775;
(void)(((((u_emit_expr())))));
alir_baris = 2776;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_set offset must be int\n")))))))))));
alir_baris = 2777;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2778;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
alir_baris = 2779;
(void)(((((u_emit_expr())))));
alir_baris = 2780;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_set value must be int\n")))))))))));
alir_baris = 2781;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2782;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2783;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2784;
return ((((0LL))));
}
alir_baris = 2786;
if ((alir_baris = 2786, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_baru")))))))))))) {
alir_baris = 2787;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_baru(")))))))))));
alir_baris = 2788;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2789;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 2790;
(void)(((((u_last_type)))) = ((((6LL)))));
alir_baris = 2791;
return ((((0LL))));
}
alir_baris = 2793;
if ((alir_baris = 2793, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_panjang")))))))))))) {
alir_baris = 2794;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_panjang(")))))))))));
alir_baris = 2795;
(void)(((((u_emit_expr())))));
alir_baris = 2796;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_panjang expects daftar_int\n")))))))))));
alir_baris = 2797;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2798;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 2799;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2800;
return ((((0LL))));
}
alir_baris = 2802;
if ((alir_baris = 2802, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ambil")))))))))))) {
alir_baris = 2803;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_ambil(")))))))))));
alir_baris = 2804;
(void)(((((u_emit_expr())))));
alir_baris = 2805;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_ambil expects daftar_int\n")))))))))));
alir_baris = 2806;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2807;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2808;
(void)(((((u_emit_expr())))));
alir_baris = 2809;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ambil index must be int\n")))))))))));
alir_baris = 2810;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2811;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2812;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2813;
return ((((0LL))));
}
alir_baris = 2815;
if ((alir_baris = 2815, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_dorong")))))))))))) {
alir_baris = 2816;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_dorong(")))))))))));
alir_baris = 2817;
(void)(((((u_emit_expr())))));
alir_baris = 2818;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_dorong expects daftar_int\n")))))))))));
alir_baris = 2819;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2820;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2821;
(void)(((((u_emit_expr())))));
alir_baris = 2822;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_dorong value must be int\n")))))))))));
alir_baris = 2823;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2824;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2825;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2826;
return ((((0LL))));
}
alir_baris = 2828;
if ((alir_baris = 2828, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ubah")))))))))))) {
alir_baris = 2829;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_ubah(")))))))))));
alir_baris = 2830;
(void)(((((u_emit_expr())))));
alir_baris = 2831;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_ubah expects daftar_int\n")))))))))));
alir_baris = 2832;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2833;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2834;
(void)(((((u_emit_expr())))));
alir_baris = 2835;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ubah index must be int\n")))))))))));
alir_baris = 2836;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2837;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
alir_baris = 2838;
(void)(((((u_emit_expr())))));
alir_baris = 2839;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ubah value must be int\n")))))))))));
alir_baris = 2840;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2841;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2842;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2843;
return ((((0LL))));
}
alir_baris = 2845;
if ((alir_baris = 2845, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_bebas")))))))))))) {
alir_baris = 2846;
if ((alir_baris = 2846, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2847;
(void)(((((u_fail(((((((int64_t)(intptr_t)"daftar_bebas needs a daftar_int variable\n")))))))))));
}
alir_baris = 2849;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_bebas(&(")))))))))));
alir_baris = 2850;
(void)(((((u_emit_expr())))));
alir_baris = 2851;
if ((alir_baris = 2851, ((((u_last_expr_name < 0LL)))))) {
alir_baris = 2852;
(void)(((((u_fail(((((((int64_t)(intptr_t)"daftar_bebas needs a daftar_int variable\n")))))))))));
}
alir_baris = 2854;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_bebas expects daftar_int\n")))))))))));
alir_baris = 2855;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2856;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2857;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2858;
return ((((0LL))));
}
alir_baris = 2860;
if ((alir_baris = 2860, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_byte")))))))))))) {
alir_baris = 2861;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ptr_byte(")))))))))));
alir_baris = 2862;
(void)(((((u_emit_expr())))));
alir_baris = 2863;
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"ptr_byte expects ptr\n")))))))))));
alir_baris = 2864;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2865;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2866;
(void)(((((u_emit_expr())))));
alir_baris = 2867;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_byte offset must be int\n")))))))))));
alir_baris = 2868;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2869;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2870;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2871;
return ((((0LL))));
}
alir_baris = 2873;
if ((alir_baris = 2873, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_dari_arr")))))))))))) {
alir_baris = 2874;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_dari_arr(")))))))))));
alir_baris = 2875;
(void)(((((u_emit_expr())))));
alir_baris = 2876;
(void)(((((u_need_array(((((((int64_t)(intptr_t)"teks_dari_arr needs an array variable\n")))))))))));
alir_baris = 2877;
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
alir_baris = 2878;
if ((alir_baris = 2878, ((((u_arr_name < 0LL)))))) {
alir_baris = 2879;
(void)(((((u_fail(((((((int64_t)(intptr_t)"teks_dari_arr needs an array name\n")))))))))));
}
alir_baris = 2881;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2882;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 2883;
(void)(((((u_emit_expr())))));
alir_baris = 2884;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"teks_dari_arr start must be int\n")))))))))));
alir_baris = 2885;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2886;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 2887;
(void)(((((u_emit_expr())))));
alir_baris = 2888;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"teks_dari_arr length must be int\n")))))))))));
alir_baris = 2889;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
alir_baris = 2890;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 2891;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 2892;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 2893;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0])))")))))))))));
alir_baris = 2894;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2895;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2896;
return ((((0LL))));
}
alir_baris = 2898;
if ((alir_baris = 2898, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"argc")))))))))))) {
alir_baris = 2899;
(void)(((((u_uses_arg)))) = ((((1LL)))));
alir_baris = 2900;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_argc")))))))))));
alir_baris = 2901;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2902;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2903;
return ((((0LL))));
}
alir_baris = 2905;
if ((alir_baris = 2905, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"arg")))))))))))) {
alir_baris = 2906;
(void)(((((u_uses_arg)))) = ((((1LL)))));
alir_baris = 2907;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_arg((int64_t)(")))))))))));
alir_baris = 2908;
(void)(((((u_emit_expr())))));
alir_baris = 2909;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arg expects int\n")))))))))));
alir_baris = 2910;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2911;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2912;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2913;
return ((((0LL))));
}
alir_baris = 2915;
if ((alir_baris = 2915, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"baca_file")))))))))))) {
alir_baris = 2916;
(void)(((((u_uses_baca)))) = ((((1LL)))));
alir_baris = 2917;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_baca_file(")))))))))));
alir_baris = 2918;
(void)(((((u_emit_expr())))));
alir_baris = 2919;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"baca_file path must be teks\n")))))))))));
alir_baris = 2920;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2921;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 2922;
(void)(((((u_emit_expr())))));
alir_baris = 2923;
(void)(((((u_need_array(((((((int64_t)(intptr_t)"baca_file needs an array variable\n")))))))))));
alir_baris = 2924;
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
alir_baris = 2925;
if ((alir_baris = 2925, ((((u_arr_name < 0LL)))))) {
alir_baris = 2926;
(void)(((((u_fail(((((((int64_t)(intptr_t)"baca_file needs an array name\n")))))))))));
}
alir_baris = 2928;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2929;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 2930;
(void)(((((u_emit_expr())))));
alir_baris = 2931;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"baca_file capacity must be int\n")))))))))));
alir_baris = 2932;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
alir_baris = 2933;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 2934;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 2935;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 2936;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0]))")))))))))));
alir_baris = 2937;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2938;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 2939;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2940;
return ((((0LL))));
}
alir_baris = 2942;
if ((alir_baris = 2942, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_arr")))))))))))) {
alir_baris = 2943;
(void)(((((u_uses_tulis)))) = ((((1LL)))));
alir_baris = 2944;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_tulis_arr(")))))))))));
alir_baris = 2945;
(void)(((((u_emit_expr())))));
alir_baris = 2946;
(void)(((((u_need_array(((((((int64_t)(intptr_t)"tulis_arr needs an array variable\n")))))))))));
alir_baris = 2947;
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
alir_baris = 2948;
if ((alir_baris = 2948, ((((u_arr_name < 0LL)))))) {
alir_baris = 2949;
(void)(((((u_fail(((((((int64_t)(intptr_t)"tulis_arr needs an array name\n")))))))))));
}
alir_baris = 2951;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2952;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 2953;
(void)(((((u_emit_expr())))));
alir_baris = 2954;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_arr start must be int\n")))))))))));
alir_baris = 2955;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2956;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 2957;
(void)(((((u_emit_expr())))));
alir_baris = 2958;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_arr length must be int\n")))))))))));
alir_baris = 2959;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
alir_baris = 2960;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 2961;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 2962;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 2963;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0]))")))))))))));
alir_baris = 2964;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2965;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 2966;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2967;
return ((((0LL))));
}
alir_baris = 2969;
(void)(((((u_slot)))) = ((((u_fn_slot(((((u_idx))))))))));
alir_baris = 2970;
if ((alir_baris = 2970, ((((u_slot < 0LL)))))) {
alir_baris = 2971;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown function\n")))))))))));
}
alir_baris = 2973;
(void)(((((u_rng_clear())))));
alir_baris = 2974;
(void)(((((u_lp_count)))) = ((((0LL)))));
alir_baris = 2975;
if ((alir_baris = 2975, ((((u_fn_ext[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ext)/sizeof(u_fn_ext[0])))]) == (1LL)))))) {
alir_baris = 2976;
if ((alir_baris = 2976, ((((u_fn_ret[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))]) == (1LL)))))) {
alir_baris = 2977;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(int32_t)")))))))))));
}
alir_baris = 2979;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ext_")))))))))));
}
alir_baris = 2981;
(void)(((((u_outtok(((((u_idx))))))))));
alir_baris = 2982;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 2983;
(void)(((((u_argn)))) = ((((0LL)))));
alir_baris = 2984;
if ((alir_baris = 2984, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 2985;
(void)(((((u_emit_expr())))));
alir_baris = 2986;
if ((alir_baris = 2986, ((((u_argn >= u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))))) {
alir_baris = 2987;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arguments\n")))))))))));
}
alir_baris = 2989;
if ((alir_baris = 2989, ((((u_last_type) != (u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_slot, (int64_t)0, 16LL), (int64_t)0, u_argn)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))])))))) {
alir_baris = 2990;
(void)(((((u_fail(((((((int64_t)(intptr_t)"argument type mismatch\n")))))))))));
}
alir_baris = 2992;
(void)(((((u_argn)))) = ((((alir_addsub(u_argn, (int64_t)0, 1LL))))));
alir_baris = 2993;
while ((alir_baris = 2993, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 2994;
(void)(((((u_advance())))));
alir_baris = 2995;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 2996;
(void)(((((u_emit_expr())))));
alir_baris = 2997;
if ((alir_baris = 2997, ((((u_argn >= u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))))) {
alir_baris = 2998;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arguments\n")))))))))));
}
alir_baris = 3000;
if ((alir_baris = 3000, ((((u_last_type) != (u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_slot, (int64_t)0, 16LL), (int64_t)0, u_argn)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))])))))) {
alir_baris = 3001;
(void)(((((u_fail(((((((int64_t)(intptr_t)"argument type mismatch\n")))))))))));
}
alir_baris = 3003;
(void)(((((u_argn)))) = ((((alir_addsub(u_argn, (int64_t)0, 1LL))))));
}
}
alir_baris = 3006;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3007;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3008;
if ((alir_baris = 3008, ((((u_argn) != (u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))))) {
alir_baris = 3009;
(void)(((((u_fail(((((((int64_t)(intptr_t)"wrong number of arguments\n")))))))))));
}
alir_baris = 3011;
(void)(((((u_last_type)))) = ((((u_fn_ret[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))])))));
alir_baris = 3012;
return ((((0LL))));
    return 0;
}

int64_t u_emit_primary(void) {
alir_baris = 3016;
int64_t u_k = 0;
alir_baris = 3017;
int64_t u_idx = 0;
alir_baris = 3018;
int64_t u_ty = 0;
alir_baris = 3019;
int64_t u_eid = 0;
alir_baris = 3020;
int64_t u_vslot = 0;
alir_baris = 3021;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3022;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3023;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3024;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 3025;
if ((alir_baris = 3025, ((((u_k) == (1LL)))))) {
alir_baris = 3026;
if ((alir_baris = 3026, ((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 3027;
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
}
alir_baris = 3029;
(void)(((((u_outn(((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]))))))))));
alir_baris = 3030;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3031;
(void)(((((u_advance())))));
alir_baris = 3032;
return ((((0LL))));
}
alir_baris = 3034;
if ((alir_baris = 3034, ((((u_k) == (2LL)))))) {
alir_baris = 3035;
(void)(((((u_emit_string_at(((((u_tpos))))))))));
alir_baris = 3036;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 3037;
(void)(((((u_advance())))));
alir_baris = 3038;
return ((((0LL))));
}
alir_baris = 3040;
if ((alir_baris = 3040, ((((u_k) == (38LL))) || (((u_k) == (39LL)))))) {
alir_baris = 3041;
if ((alir_baris = 3041, ((((u_k) == (38LL)))))) {
alir_baris = 3042;
(void)(((((u_outs(((((((int64_t)(intptr_t)"1")))))))))));
} else {
alir_baris = 3044;
(void)(((((u_outs(((((((int64_t)(intptr_t)"0")))))))))));
}
alir_baris = 3046;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3047;
(void)(((((u_advance())))));
alir_baris = 3048;
return ((((0LL))));
}
alir_baris = 3050;
if ((alir_baris = 3050, ((((u_k) == (3LL)))))) {
alir_baris = 3051;
(void)(((((u_idx)))) = ((((u_tpos)))));
alir_baris = 3052;
(void)(((((u_last_expr_name)))) = ((((u_idx)))));
alir_baris = 3053;
(void)(((((u_advance())))));
alir_baris = 3054;
if ((alir_baris = 3054, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 3055;
(void)(((((u_advance())))));
alir_baris = 3056;
(void)(((((u_emit_call(((((u_idx))))))))));
alir_baris = 3057;
(void)(((((u_rng_clear())))));
alir_baris = 3058;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3059;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3060;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3061;
return ((((0LL))));
}
alir_baris = 3063;
(void)(((((u_ty)))) = ((((u_lookup_sym(((((u_idx))))))))));
alir_baris = 3064;
if ((alir_baris = 3064, ((((u_ty) == (0LL)))))) {
alir_baris = 3065;
(void)(((((u_eid)))) = ((((u_variant_enum(((((u_idx))))))))));
alir_baris = 3066;
if ((alir_baris = 3066, ((((u_eid < 0LL)))))) {
alir_baris = 3067;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown variable\n")))))))))));
}
alir_baris = 3069;
(void)(((((u_vslot)))) = ((((u_enum_variant_slot(((((u_eid)))), ((((u_idx))))))))));
alir_baris = 3070;
(void)(((((u_outn(((((alir_addsub(u_vslot, (int64_t)1, alir_muldivmod(u_eid, (int64_t)0, 32LL))))))))))));
alir_baris = 3071;
(void)(((((u_last_type)))) = ((((alir_addsub(200LL, (int64_t)0, u_eid))))));
alir_baris = 3072;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3073;
return ((((0LL))));
}
alir_baris = 3075;
if ((alir_baris = 3075, ((((u_ty) == (1LL)))))) {
alir_baris = 3076;
(void)(((((u_last_plain_name)))) = ((((u_idx)))));
}
alir_baris = 3078;
(void)(((((u_last_type)))) = ((((u_ty)))));
alir_baris = 3079;
(void)(((((u_last_lvalue)))) = ((((1LL)))));
alir_baris = 3080;
(void)(((((u_outtok(((((u_idx))))))))));
alir_baris = 3081;
return ((((0LL))));
}
alir_baris = 3083;
if ((alir_baris = 3083, ((((u_k) == (18LL)))))) {
alir_baris = 3084;
(void)(((((u_advance())))));
alir_baris = 3085;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3086;
(void)(((((u_emit_expr())))));
alir_baris = 3087;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3088;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3089;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3090;
return ((((0LL))));
}
alir_baris = 3092;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected expression\n")))))))))));
alir_baris = 3093;
return ((((0LL))));
    return 0;
}

int64_t u_emit_postfix(void) {
alir_baris = 3096;
int64_t u_name_idx = 0;
alir_baris = 3097;
int64_t u_base_ty = 0;
alir_baris = 3098;
int64_t u_base_lv = 0;
alir_baris = 3099;
int64_t u_field_idx = 0;
alir_baris = 3100;
int64_t u_fslot = 0;
alir_baris = 3101;
(void)(((((u_emit_primary())))));
alir_baris = 3102;
(void)(((((u_name_idx)))) = ((((u_last_expr_name)))));
alir_baris = 3103;
(void)(((((u_base_ty)))) = ((((u_last_type)))));
alir_baris = 3104;
(void)(((((u_base_lv)))) = ((((u_last_lvalue)))));
alir_baris = 3105;
while ((alir_baris = 3105, ((((1LL)))))) {
alir_baris = 3106;
if ((alir_baris = 3106, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL)))))) {
alir_baris = 3107;
if ((alir_baris = 3107, ((((u_name_idx < 0LL)))))) {
alir_baris = 3108;
(void)(((((u_fail(((((((int64_t)(intptr_t)"only a variable can be indexed\n")))))))))));
}
alir_baris = 3110;
if ((alir_baris = 3110, ((({ int64_t alir_e111_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_base_ty))))))); int64_t alir_e111_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e111_r = (alir_e111_0  == alir_e111_1); alir_e111_r; }))))) {
alir_baris = 3111;
(void)(((((u_fail(((((((int64_t)(intptr_t)"only an array can be indexed\n")))))))))));
}
alir_baris = 3113;
(void)(((((u_advance())))));
alir_baris = 3114;
(void)(((((({ int64_t alir_q112_0 = ((((u_name_idx)))); int64_t alir_q112_1 = ((((u_array_size_of(((((u_name_idx))))))))); u_check_static_index(alir_q112_0, alir_q112_1); }))))));
alir_baris = 3115;
if ((alir_baris = 3115, ((((u_cc_index_hit) == (1LL)))))) {
alir_baris = 3116;
(void)(((((u_cap_push())))));
alir_baris = 3117;
(void)(((((u_emit_expr())))));
alir_baris = 3118;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3119;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3120;
(void)(((((u_cap_pop())))));
alir_baris = 3121;
(void)(((((u_outc(((((91LL))))))))));
alir_baris = 3122;
(void)(((((u_outnum(((((u_cc_index_val))))))))));
alir_baris = 3123;
(void)(((((u_outc(((((93LL))))))))));
} else if ((alir_baris = 3124, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3125;
(void)(((((u_outc(((((91LL))))))))));
alir_baris = 3126;
(void)(((((u_emit_expr())))));
alir_baris = 3127;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3128;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3129;
(void)(((((u_outc(((((93LL))))))))));
} else if ((alir_baris = 3130, ((({ int64_t alir_e114_0 = (int64_t)(intptr_t)((({ int64_t alir_q113_0 = ((((u_tpos)))); int64_t alir_q113_1 = ((((u_array_size_of(((((u_name_idx))))))))); u_iv_safe(alir_q113_0, alir_q113_1); }))); int64_t alir_e114_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e114_r = (alir_e114_0  == alir_e114_1); alir_e114_r; }))))) {
alir_baris = 3131;
(void)(((((u_outc(((((91LL))))))))));
alir_baris = 3132;
(void)(((((u_emit_expr())))));
alir_baris = 3133;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3134;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3135;
(void)(((((u_outc(((((93LL))))))))));
} else {
alir_baris = 3137;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[alir_idx((int64_t)(")))))))))));
alir_baris = 3138;
(void)(((((u_emit_expr())))));
alir_baris = 3139;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3140;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3141;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(sizeof(")))))))))));
alir_baris = 3142;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 3143;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 3144;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 3145;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0])))]")))))))))));
}


alir_baris = 3147;
(void)(((((u_base_ty)))) = ((((u_array_element_type(((((u_base_ty))))))))));
alir_baris = 3148;
(void)(((((u_last_type)))) = ((((u_base_ty)))));
alir_baris = 3149;
(void)(((((u_last_expr_name)))) = ((((u_name_idx)))));
alir_baris = 3150;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3151;
(void)(((((u_last_lvalue)))) = ((((1LL)))));
} else if ((alir_baris = 3152, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (41LL)))))) {
alir_baris = 3153;
(void)(((((u_advance())))));
alir_baris = 3154;
(void)(((((u_field_idx)))) = ((((u_tpos)))));
alir_baris = 3155;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 3156;
if ((alir_baris = 3156, ((((u_base_ty < 100LL))) || (((u_base_ty >= 200LL)))))) {
alir_baris = 3157;
(void)(((((u_fail(((((((int64_t)(intptr_t)"field access needs a struct value\n")))))))))));
}
alir_baris = 3159;
(void)(((((u_fslot)))) = ((((u_struct_field_slot(((((alir_addsub(u_base_ty, (int64_t)1, 100LL))))), ((((u_field_idx))))))))));
alir_baris = 3160;
if ((alir_baris = 3160, ((((u_fslot < 0LL)))))) {
alir_baris = 3161;
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct has no such field\n")))))))))));
}
alir_baris = 3163;
(void)(((((u_outc(((((46LL))))))))));
alir_baris = 3164;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_f_")))))))))));
alir_baris = 3165;
(void)(((((u_outraw(((((u_field_idx))))))))));
alir_baris = 3166;
(void)(((((u_base_ty)))) = ((((u_st_field_ty[alir_idx((int64_t)(((((u_fslot))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))])))));
alir_baris = 3167;
(void)(((((u_last_type)))) = ((((u_base_ty)))));
alir_baris = 3168;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3169;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3170;
if ((alir_baris = 3170, ((((u_base_lv) == (0LL)))))) {
alir_baris = 3171;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
} else {
alir_baris = 3173;
(void)(((((u_last_lvalue)))) = ((((2LL)))));
}
alir_baris = 3175;
(void)(((((u_base_lv)))) = ((((u_last_lvalue)))));
alir_baris = 3176;
(void)(((((u_name_idx)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
alir_baris = 3178;
return ((((0LL))));
}

}
alir_baris = 3181;
return ((((0LL))));
    return 0;
}

int64_t u_emit_unary(void) {
alir_baris = 3184;
int64_t u_k = 0;
alir_baris = 3185;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 3186;
if ((alir_baris = 3186, ((((u_k) == (5LL))) || (((u_k) == (17LL)))))) {
alir_baris = 3187;
(void)(((((u_advance())))));
alir_baris = 3188;
if ((alir_baris = 3188, ((((u_k) == (5LL)))))) {
alir_baris = 3189;
if ((alir_baris = 3189, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)) && ((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 3190;
(void)(((((u_advance())))));
alir_baris = 3191;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(-9223372036854775807LL - 1LL)")))))))))));
} else if ((alir_baris = 3192, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3193;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3194;
(void)(((((u_outc(((((45LL))))))))));
alir_baris = 3195;
(void)(((((u_emit_unary())))));
alir_baris = 3196;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"unary operator expects int\n")))))))))));
alir_baris = 3197;
(void)(((((u_outc(((((41LL))))))))));
} else {
alir_baris = 3199;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_neg(")))))))))));
alir_baris = 3200;
(void)(((((u_emit_unary())))));
alir_baris = 3201;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"unary operator expects int\n")))))))))));
alir_baris = 3202;
(void)(((((u_outc(((((41LL))))))))));
}

alir_baris = 3204;
(void)(((((u_last_type)))) = ((((1LL)))));
} else {
alir_baris = 3206;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3207;
(void)(((((u_outc(((((33LL))))))))));
alir_baris = 3208;
(void)(((((u_emit_unary())))));
alir_baris = 3209;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical not expects bool\n")))))))))));
alir_baris = 3210;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3211;
(void)(((((u_last_type)))) = ((((4LL)))));
}
alir_baris = 3213;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3214;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3215;
return ((((0LL))));
}
alir_baris = 3217;
(void)(((((u_emit_postfix())))));
alir_baris = 3218;
return ((((0LL))));
    return 0;
}

int64_t u_emit_mul(void) {
alir_baris = 3221;
int64_t u_count = 0;
alir_baris = 3222;
int64_t u_op = 0;
alir_baris = 3223;
int64_t u_k = 0;
alir_baris = 3224;
int64_t u_level = 0;
alir_baris = 3225;
int64_t u_op_start = 0;
alir_baris = 3226;
int64_t u_any_call = 0;
alir_baris = 3227;
(void)(((((u_level)))) = ((((u_cap_depth)))));
alir_baris = 3228;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 3229;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3230;
(void)(((((u_cap_push())))));
alir_baris = 3231;
(void)(((((u_emit_unary())))));
alir_baris = 3232;
(void)(((((u_cap_pop())))));
alir_baris = 3233;
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
alir_baris = 3234;
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
alir_baris = 3235;
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
alir_baris = 3236;
while ((alir_baris = 3236, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (6LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (7LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (8LL)))))) {
alir_baris = 3237;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3238;
(void)(((((u_op)))) = ((((0LL)))));
alir_baris = 3239;
if ((alir_baris = 3239, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (7LL)))))) {
alir_baris = 3240;
(void)(((((u_op)))) = ((((1LL)))));
} else if ((alir_baris = 3241, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (8LL)))))) {
alir_baris = 3242;
(void)(((((u_op)))) = ((((2LL)))));
}

alir_baris = 3244;
(void)(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))) = ((((u_op)))));
alir_baris = 3245;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 3246;
if ((alir_baris = 3246, ((((u_count >= 127LL)))))) {
alir_baris = 3247;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too complex\n")))))))))));
}
alir_baris = 3249;
(void)(((((u_advance())))));
alir_baris = 3250;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3251;
(void)(((((u_cap_push())))));
alir_baris = 3252;
(void)(((((u_emit_unary())))));
alir_baris = 3253;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3254;
(void)(((((u_cap_pop())))));
alir_baris = 3255;
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
alir_baris = 3256;
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
alir_baris = 3257;
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
}
alir_baris = 3259;
if ((alir_baris = 3259, ((((u_count) == (0LL)))))) {
alir_baris = 3260;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3261;
return ((((0LL))));
}
alir_baris = 3263;
(void)(((((u_any_call)))) = ((((0LL)))));
alir_baris = 3264;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3265;
while ((alir_baris = 3265, ((((u_k <= u_count)))))) {
alir_baris = 3266;
if ((alir_baris = 3266, ((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]) == (1LL)))))) {
alir_baris = 3267;
(void)(((((u_any_call)))) = ((((1LL)))));
}
alir_baris = 3269;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3271;
if ((alir_baris = 3271, ((((u_any_call) == (1LL)))))) {
alir_baris = 3272;
(void)(((((u_emit_arith_seq(((((u_level)))), ((((u_count)))), ((((1LL))))))))));
alir_baris = 3273;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3274;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3275;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3276;
return ((((0LL))));
}
alir_baris = 3278;
if ((alir_baris = 3278, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3279;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3280;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3281;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3282;
while ((alir_baris = 3282, ((((u_k < u_count)))))) {
alir_baris = 3283;
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
alir_baris = 3284;
if ((alir_baris = 3284, ((((u_op) == (0LL)))))) {
alir_baris = 3285;
(void)(((((u_outc(((((42LL))))))))));
} else if ((alir_baris = 3286, ((((u_op) == (1LL)))))) {
alir_baris = 3287;
(void)(((((u_outc(((((47LL))))))))));
} else {
alir_baris = 3289;
(void)(((((u_outc(((((37LL))))))))));
}

alir_baris = 3291;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3292;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3294;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3295;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3296;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3297;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3298;
return ((((0LL))));
}
alir_baris = 3300;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3301;
while ((alir_baris = 3301, ((((u_k < u_count)))))) {
alir_baris = 3302;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_muldivmod(")))))))))));
alir_baris = 3303;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3305;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3306;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3307;
while ((alir_baris = 3307, ((((u_k < u_count)))))) {
alir_baris = 3308;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
alir_baris = 3309;
(void)(((((u_outnum(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))))))));
alir_baris = 3310;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3311;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3312;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 3313;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3315;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3316;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3317;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3318;
return ((((0LL))));
    return 0;
}

int64_t u_emit_add(void) {
alir_baris = 3322;
int64_t u_count = 0;
alir_baris = 3323;
int64_t u_op = 0;
alir_baris = 3324;
int64_t u_k = 0;
alir_baris = 3325;
int64_t u_level = 0;
alir_baris = 3326;
int64_t u_op_start = 0;
alir_baris = 3327;
int64_t u_any_call = 0;
alir_baris = 3328;
(void)(((((u_level)))) = ((((u_cap_depth)))));
alir_baris = 3329;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 3330;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3331;
(void)(((((u_cap_push())))));
alir_baris = 3332;
(void)(((((u_emit_mul())))));
alir_baris = 3333;
(void)(((((u_cap_pop())))));
alir_baris = 3334;
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
alir_baris = 3335;
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
alir_baris = 3336;
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
alir_baris = 3337;
while ((alir_baris = 3337, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (4LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 3338;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3339;
(void)(((((u_op)))) = ((((0LL)))));
alir_baris = 3340;
if ((alir_baris = 3340, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 3341;
(void)(((((u_op)))) = ((((1LL)))));
}
alir_baris = 3343;
(void)(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))) = ((((u_op)))));
alir_baris = 3344;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 3345;
if ((alir_baris = 3345, ((((u_count >= 127LL)))))) {
alir_baris = 3346;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too complex\n")))))))))));
}
alir_baris = 3348;
(void)(((((u_advance())))));
alir_baris = 3349;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3350;
(void)(((((u_cap_push())))));
alir_baris = 3351;
(void)(((((u_emit_mul())))));
alir_baris = 3352;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3353;
(void)(((((u_cap_pop())))));
alir_baris = 3354;
(void)(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))) = ((((u_cap_last_base)))));
alir_baris = 3355;
(void)(((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))])))) = ((((u_cap_last_len)))));
alir_baris = 3356;
(void)(((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))])))) = ((((u_span_has_call(((((u_op_start)))), ((((u_tpos))))))))));
}
alir_baris = 3358;
if ((alir_baris = 3358, ((((u_count) == (0LL)))))) {
alir_baris = 3359;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3360;
return ((((0LL))));
}
alir_baris = 3362;
(void)(((((u_any_call)))) = ((((0LL)))));
alir_baris = 3363;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3364;
while ((alir_baris = 3364, ((((u_k <= u_count)))))) {
alir_baris = 3365;
if ((alir_baris = 3365, ((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]) == (1LL)))))) {
alir_baris = 3366;
(void)(((((u_any_call)))) = ((((1LL)))));
}
alir_baris = 3368;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3370;
if ((alir_baris = 3370, ((((u_any_call) == (1LL)))))) {
alir_baris = 3371;
(void)(((((u_emit_arith_seq(((((u_level)))), ((((u_count)))), ((((0LL))))))))));
alir_baris = 3372;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3373;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3374;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3375;
return ((((0LL))));
}
alir_baris = 3377;
if ((alir_baris = 3377, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3378;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3379;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3380;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3381;
while ((alir_baris = 3381, ((((u_k < u_count)))))) {
alir_baris = 3382;
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
alir_baris = 3383;
if ((alir_baris = 3383, ((((u_op) == (0LL)))))) {
alir_baris = 3384;
(void)(((((u_outc(((((43LL))))))))));
} else {
alir_baris = 3386;
(void)(((((u_outc(((((45LL))))))))));
}
alir_baris = 3388;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3389;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3391;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3392;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3393;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3394;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3395;
return ((((0LL))));
}
alir_baris = 3397;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3398;
while ((alir_baris = 3398, ((((u_k < u_count)))))) {
alir_baris = 3399;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_addsub(")))))))))));
alir_baris = 3400;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3402;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3403;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3404;
while ((alir_baris = 3404, ((((u_k < u_count)))))) {
alir_baris = 3405;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
alir_baris = 3406;
(void)(((((u_outnum(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))))))));
alir_baris = 3407;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3408;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3409;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 3410;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3412;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3413;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3414;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3415;
return ((((0LL))));
    return 0;
}

int64_t u_emit_rel(void) {
alir_baris = 3419;
int64_t u_had = 0;
alir_baris = 3420;
int64_t u_op = 0;
alir_baris = 3421;
int64_t u_start = 0;
alir_baris = 3422;
int64_t u_lend = 0;
alir_baris = 3423;
int64_t u_rstart = 0;
alir_baris = 3424;
int64_t u_rend = 0;
alir_baris = 3425;
int64_t u_lbase = 0;
alir_baris = 3426;
int64_t u_llen = 0;
alir_baris = 3427;
int64_t u_rbase = 0;
alir_baris = 3428;
int64_t u_rlen = 0;
alir_baris = 3429;
int64_t u_lcall = 0;
alir_baris = 3430;
int64_t u_rcall = 0;
alir_baris = 3431;
int64_t u_id = 0;
alir_baris = 3432;
int64_t u_entry_top = 0;
alir_baris = 3433;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3434;
if ((alir_baris = 3434, ((({ int64_t alir_e115_0 = (int64_t)(intptr_t)((u_expr_has_call_here())); int64_t alir_e115_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e115_r = (alir_e115_0  == alir_e115_1); alir_e115_r; }))))) {
alir_baris = 3435;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3436;
(void)(((((u_emit_add())))));
alir_baris = 3437;
if ((alir_baris = 3437, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3438;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3439;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3440;
if ((alir_baris = 3440, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL)))))) {
alir_baris = 3441;
(void)(((((u_advance())))));
alir_baris = 3442;
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if ((alir_baris = 3443, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL)))))) {
alir_baris = 3444;
(void)(((((u_advance())))));
alir_baris = 3445;
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if ((alir_baris = 3446, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL)))))) {
alir_baris = 3447;
(void)(((((u_advance())))));
alir_baris = 3448;
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
alir_baris = 3450;
(void)(((((u_advance())))));
alir_baris = 3451;
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


alir_baris = 3453;
(void)(((((u_emit_add())))));
alir_baris = 3454;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3455;
if ((alir_baris = 3455, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3456;
(void)(((((u_fail(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
}
}
alir_baris = 3459;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3460;
if ((alir_baris = 3460, ((((u_had) == (1LL)))))) {
alir_baris = 3461;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3462;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3463;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3465;
return ((((0LL))));
}
alir_baris = 3467;
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
alir_baris = 3468;
(void)(((((u_start)))) = ((((u_tpos)))));
alir_baris = 3469;
(void)(((((u_cap_push())))));
alir_baris = 3470;
(void)(((((u_emit_add())))));
alir_baris = 3471;
(void)(((((u_cap_pop())))));
alir_baris = 3472;
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
alir_baris = 3473;
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
alir_baris = 3474;
(void)(((((u_lend)))) = ((((u_tpos)))));
alir_baris = 3475;
(void)(((((u_lcall)))) = ((((u_span_has_call(((((u_start)))), ((((u_lend))))))))));
alir_baris = 3476;
if ((alir_baris = 3476, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3477;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3478;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3479;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 3480;
(void)(((((u_advance())))));
alir_baris = 3481;
(void)(((((u_rstart)))) = ((((u_tpos)))));
alir_baris = 3482;
(void)(((((u_cap_push())))));
alir_baris = 3483;
(void)(((((u_emit_add())))));
alir_baris = 3484;
(void)(((((u_cap_pop())))));
alir_baris = 3485;
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
alir_baris = 3486;
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
alir_baris = 3487;
(void)(((((u_rend)))) = ((((u_tpos)))));
alir_baris = 3488;
(void)(((((u_rcall)))) = ((((u_span_has_call(((((u_rstart)))), ((((u_rend))))))))));
alir_baris = 3489;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3490;
if ((alir_baris = 3490, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3491;
(void)(((((u_fail(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
}
alir_baris = 3493;
if ((alir_baris = 3493, ((((u_lcall) == (1LL))) || (((u_rcall) == (1LL)))))) {
alir_baris = 3494;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 3495;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 3496;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_c")))))))))));
alir_baris = 3497;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3498;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (")))))))))));
alir_baris = 3499;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3500;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); int64_t alir_c")))))))))));
alir_baris = 3501;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3502;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1 = (")))))))))));
alir_baris = 3503;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3504;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); (alir_c")))))))))));
alir_baris = 3505;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3506;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 ")))))))))));
alir_baris = 3507;
if ((alir_baris = 3507, ((((u_op) == (9LL)))))) {
alir_baris = 3508;
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if ((alir_baris = 3509, ((((u_op) == (10LL)))))) {
alir_baris = 3510;
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if ((alir_baris = 3511, ((((u_op) == (11LL)))))) {
alir_baris = 3512;
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
alir_baris = 3514;
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


alir_baris = 3516;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_c")))))))))));
alir_baris = 3517;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3518;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1); })")))))))))));
} else {
alir_baris = 3520;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3521;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3522;
if ((alir_baris = 3522, ((((u_op) == (9LL)))))) {
alir_baris = 3523;
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if ((alir_baris = 3524, ((((u_op) == (10LL)))))) {
alir_baris = 3525;
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if ((alir_baris = 3526, ((((u_op) == (11LL)))))) {
alir_baris = 3527;
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
alir_baris = 3529;
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


alir_baris = 3531;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3532;
(void)(((((u_outc(((((41LL))))))))));
}
} else {
alir_baris = 3535;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3536;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3537;
(void)(((((u_outc(((((41LL))))))))));
}
alir_baris = 3539;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3540;
if ((alir_baris = 3540, ((((u_had) == (1LL)))))) {
alir_baris = 3541;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3542;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3543;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3545;
return ((((0LL))));
    return 0;
}

int64_t u_emit_eq(void) {
alir_baris = 3549;
int64_t u_had = 0;
alir_baris = 3550;
int64_t u_cur = 0;
alir_baris = 3551;
int64_t u_start = 0;
alir_baris = 3552;
int64_t u_rstart = 0;
alir_baris = 3553;
int64_t u_neg = 0;
alir_baris = 3554;
int64_t u_id = 0;
alir_baris = 3555;
int64_t u_ty = 0;
alir_baris = 3556;
int64_t u_count = 0;
alir_baris = 3557;
int64_t u_entry_top = 0;
alir_baris = 3558;
int64_t u_lbase = 0;
alir_baris = 3559;
int64_t u_llen = 0;
alir_baris = 3560;
int64_t u_rbase = 0;
alir_baris = 3561;
int64_t u_rlen = 0;
alir_baris = 3562;
if ((alir_baris = 3562, ((({ int64_t alir_e116_0 = (int64_t)(intptr_t)((u_expr_has_call_here())); int64_t alir_e116_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e116_r = (alir_e116_0  == alir_e116_1); alir_e116_r; }))))) {
alir_baris = 3563;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3564;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 3565;
(void)(((((u_cap_push())))));
alir_baris = 3566;
(void)(((((u_emit_rel())))));
alir_baris = 3567;
(void)(((((u_cap_pop())))));
alir_baris = 3568;
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
alir_baris = 3569;
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
alir_baris = 3570;
(void)(((((u_cur)))) = ((((u_last_type)))));
alir_baris = 3571;
if ((alir_baris = 3571, ((((u_cur) == (2LL)) && (((((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))))))))) {
alir_baris = 3572;
if ((alir_baris = 3572, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL)))))) {
alir_baris = 3573;
(void)(((((u_advance())))));
alir_baris = 3574;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)(")))))))))));
} else {
alir_baris = 3576;
(void)(((((u_advance())))));
alir_baris = 3577;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 3578;
(void)(((((u_outs(((((((int64_t)(intptr_t)"!(alir_teks_eq((const char *)(intptr_t)(")))))))))));
}
alir_baris = 3580;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3581;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
alir_baris = 3582;
(void)(((((u_emit_rel())))));
alir_baris = 3583;
if ((alir_baris = 3583, ((((u_last_type) != (2LL)))))) {
alir_baris = 3584;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3586;
if ((alir_baris = 3586, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3587;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3589;
if ((alir_baris = 3589, ((((u_neg) == (1LL)))))) {
alir_baris = 3590;
(void)(((((u_outs(((((((int64_t)(intptr_t)")))")))))))))));
} else {
alir_baris = 3592;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
}
alir_baris = 3594;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3595;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3596;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3597;
return ((((0LL))));
}
alir_baris = 3599;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3600;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3601;
while ((alir_baris = 3601, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3602;
if ((alir_baris = 3602, ((((u_had) == (0LL)))))) {
alir_baris = 3603;
if ((alir_baris = 3603, ((((u_cur) != (1LL)) && ((u_cur) != (4LL)) && ((u_cur) != (5LL)) && ((u_cur) != (6LL)) && ((u_cur < 200LL)))))) {
alir_baris = 3604;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality expects int, bool, ptr, or enum\n")))))))))));
}
}
alir_baris = 3607;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3608;
if ((alir_baris = 3608, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL)))))) {
alir_baris = 3609;
(void)(((((u_advance())))));
alir_baris = 3610;
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
} else {
alir_baris = 3612;
(void)(((((u_advance())))));
alir_baris = 3613;
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
}
alir_baris = 3615;
(void)(((((u_emit_rel())))));
alir_baris = 3616;
if ((alir_baris = 3616, ((((u_last_type) != (u_cur)))))) {
alir_baris = 3617;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3619;
(void)(((((u_cur)))) = ((((4LL)))));
}
alir_baris = 3621;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3622;
if ((alir_baris = 3622, ((((u_had) == (1LL)))))) {
alir_baris = 3623;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3624;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3625;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3627;
return ((((0LL))));
}
alir_baris = 3629;
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
alir_baris = 3630;
(void)(((((u_start)))) = ((((u_tpos)))));
alir_baris = 3631;
(void)(((((u_cap_push())))));
alir_baris = 3632;
(void)(((((u_emit_rel())))));
alir_baris = 3633;
(void)(((((u_cap_pop())))));
alir_baris = 3634;
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
alir_baris = 3635;
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
alir_baris = 3636;
(void)(((((u_cur)))) = ((((u_last_type)))));
alir_baris = 3637;
if ((alir_baris = 3637, ((((u_cur) == (2LL)) && (((((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))))))))) {
alir_baris = 3638;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 3639;
if ((alir_baris = 3639, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3640;
(void)(((((u_neg)))) = ((((1LL)))));
}
alir_baris = 3642;
(void)(((((u_advance())))));
alir_baris = 3643;
(void)(((((u_rstart)))) = ((((u_tpos)))));
alir_baris = 3644;
(void)(((((u_cap_push())))));
alir_baris = 3645;
(void)(((((u_emit_rel())))));
alir_baris = 3646;
(void)(((((u_cap_pop())))));
alir_baris = 3647;
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
alir_baris = 3648;
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
alir_baris = 3649;
if ((alir_baris = 3649, ((((u_last_type) != (2LL)))))) {
alir_baris = 3650;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3652;
if ((alir_baris = 3652, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3653;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3655;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 3656;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 3657;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_e")))))))))));
alir_baris = 3658;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3659;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3660;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3661;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); int64_t alir_e")))))))))));
alir_baris = 3662;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3663;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1 = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3664;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3665;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 3666;
if ((alir_baris = 3666, ((((u_neg) == (1LL)))))) {
alir_baris = 3667;
(void)(((((u_outs(((((((int64_t)(intptr_t)"!(")))))))))));
}
alir_baris = 3669;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)alir_e")))))))))));
alir_baris = 3670;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3671;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0, (const char *)(intptr_t)alir_e")))))))))));
alir_baris = 3672;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3673;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1)")))))))))));
alir_baris = 3674;
if ((alir_baris = 3674, ((((u_neg) == (1LL)))))) {
alir_baris = 3675;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
}
alir_baris = 3677;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
alir_baris = 3678;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3679;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3680;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3681;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3682;
return ((((0LL))));
}
alir_baris = 3684;
if ((alir_baris = 3684, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (13LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (14LL)))))) {
alir_baris = 3685;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3686;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3687;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3688;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3689;
return ((((0LL))));
}
alir_baris = 3691;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3692;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 3693;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 3694;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_e")))))))))));
alir_baris = 3695;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3696;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3697;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3698;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 3699;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 3700;
while ((alir_baris = 3700, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3701;
if ((alir_baris = 3701, ((((u_had) == (0LL)))))) {
alir_baris = 3702;
if ((alir_baris = 3702, ((((u_cur) != (1LL)) && ((u_cur) != (4LL)) && ((u_cur) != (5LL)) && ((u_cur) != (6LL)) && ((u_cur < 200LL)))))) {
alir_baris = 3703;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality expects int, bool, ptr, or enum\n")))))))))));
}
}
alir_baris = 3706;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3707;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 3708;
if ((alir_baris = 3708, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3709;
(void)(((((u_neg)))) = ((((1LL)))));
}
alir_baris = 3711;
(void)(((((u_advance())))));
alir_baris = 3712;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3713;
(void)(((((u_rstart)))) = ((((u_tpos)))));
alir_baris = 3714;
(void)(((((u_cap_push())))));
alir_baris = 3715;
(void)(((((u_emit_rel())))));
alir_baris = 3716;
(void)(((((u_cap_pop())))));
alir_baris = 3717;
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
alir_baris = 3718;
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
alir_baris = 3719;
(void)(((((u_ty)))) = ((((u_last_type)))));
alir_baris = 3720;
if ((alir_baris = 3720, ((((u_ty) != (u_cur)))))) {
alir_baris = 3721;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3723;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_e")))))))))));
alir_baris = 3724;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3725;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 3726;
(void)(((((u_outnum(((((alir_addsub(u_count, (int64_t)0, 1LL)))))))))));
alir_baris = 3727;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3728;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3729;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 3730;
if ((alir_baris = 3730, ((((u_count) == (0LL)))))) {
alir_baris = 3731;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_e")))))))))));
alir_baris = 3732;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3733;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r = (alir_e")))))))))));
alir_baris = 3734;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3735;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 ")))))))))));
alir_baris = 3736;
if ((alir_baris = 3736, ((((u_neg) == (1LL)))))) {
alir_baris = 3737;
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
} else {
alir_baris = 3739;
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
}
alir_baris = 3741;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3742;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3743;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1); ")))))))))));
} else {
alir_baris = 3745;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3746;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3747;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r = (alir_e")))))))))));
alir_baris = 3748;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3749;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r ")))))))))));
alir_baris = 3750;
if ((alir_baris = 3750, ((((u_neg) == (1LL)))))) {
alir_baris = 3751;
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
} else {
alir_baris = 3753;
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
}
alir_baris = 3755;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3756;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3757;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 3758;
(void)(((((u_outnum(((((alir_addsub(u_count, (int64_t)0, 1LL)))))))))));
alir_baris = 3759;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
}
alir_baris = 3761;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 3762;
(void)(((((u_cur)))) = ((((4LL)))));
}
alir_baris = 3764;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3765;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3766;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r; })")))))))))));
alir_baris = 3767;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3768;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3769;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3770;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3771;
return ((((0LL))));
    return 0;
}

int64_t u_emit_and(void) {
alir_baris = 3775;
int64_t u_had = 0;
alir_baris = 3776;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3777;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3778;
(void)(((((u_emit_eq())))));
alir_baris = 3779;
while ((alir_baris = 3779, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 3780;
if ((alir_baris = 3780, ((((u_had) == (0LL)))))) {
alir_baris = 3781;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3783;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3784;
(void)(((((u_advance())))));
alir_baris = 3785;
(void)(((((u_outs(((((((int64_t)(intptr_t)" && ")))))))))));
alir_baris = 3786;
(void)(((((u_emit_eq())))));
alir_baris = 3787;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3789;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3790;
if ((alir_baris = 3790, ((((u_had) == (1LL)))))) {
alir_baris = 3791;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3792;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3793;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3795;
return ((((0LL))));
    return 0;
}

int64_t u_emit_or(void) {
alir_baris = 3799;
int64_t u_had = 0;
alir_baris = 3800;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3801;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3802;
(void)(((((u_emit_and())))));
alir_baris = 3803;
while ((alir_baris = 3803, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (16LL)))))) {
alir_baris = 3804;
if ((alir_baris = 3804, ((((u_had) == (0LL)))))) {
alir_baris = 3805;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3807;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3808;
(void)(((((u_advance())))));
alir_baris = 3809;
(void)(((((u_outs(((((((int64_t)(intptr_t)" || ")))))))))));
alir_baris = 3810;
(void)(((((u_emit_and())))));
alir_baris = 3811;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3813;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3814;
if ((alir_baris = 3814, ((((u_had) == (1LL)))))) {
alir_baris = 3815;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3816;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3817;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3819;
return ((((0LL))));
    return 0;
}

int64_t u_emit_expr(void) {
alir_baris = 3823;
int64_t u_i = 0;
alir_baris = 3824;
int64_t u_idx = 0;
alir_baris = 3825;
int64_t u_matched = 0;
alir_baris = 3826;
if ((alir_baris = 3826, ((((u_replay_active) == (1LL)))))) {
alir_baris = 3827;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 3828;
(void)(((((u_matched)))) = ((((0LL)))));
alir_baris = 3829;
while ((alir_baris = 3829, ((((u_i < u_replay_count)) && ((u_matched) == (0LL)))))) {
alir_baris = 3830;
(void)(((((u_idx)))) = ((((alir_addsub(u_replay_base, (int64_t)0, u_i))))));
alir_baris = 3831;
if ((alir_baris = 3831, ((((u_tpos) == (u_arg_spos[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))])))))) {
alir_baris = 3832;
(void)(((((u_matched)))) = ((((1LL)))));
alir_baris = 3833;
if ((alir_baris = 3833, ((({ int64_t alir_e117_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_arg_ty[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))]))))))); int64_t alir_e117_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e117_r = (alir_e117_0  == alir_e117_1); alir_e117_r; }))))) {
alir_baris = 3834;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_q")))))))))));
alir_baris = 3835;
(void)(((((u_outnum(((((u_replay_id))))))))));
alir_baris = 3836;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 3837;
(void)(((((u_outnum(((((u_i))))))))));
alir_baris = 3838;
(void)(((((u_last_type)))) = ((((u_arg_ty[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))])))));
alir_baris = 3839;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3840;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3841;
(void)(((((u_last_expr_name)))) = ((((u_arg_name[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_name)/sizeof(u_arg_name[0])))])))));
alir_baris = 3842;
(void)(((((u_tpos)))) = ((((u_arg_epos[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))])))));
alir_baris = 3843;
return ((((0LL))));
}
} else {
alir_baris = 3846;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
}
alir_baris = 3849;
if ((alir_baris = 3849, ((((u_matched) == (0LL)))))) {
alir_baris = 3850;
(void)(((((u_fail(((((((int64_t)(intptr_t)"internal error: call replay mismatch\n")))))))))));
}
}
alir_baris = 3853;
if ((alir_baris = 3853, ((((u_expr_depth >= 256LL)))))) {
alir_baris = 3854;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
alir_baris = 3856;
(void)(((((u_expr_depth)))) = ((((alir_addsub(u_expr_depth, (int64_t)0, 1LL))))));
alir_baris = 3857;
(void)(((((u_emit_or())))));
alir_baris = 3858;
(void)(((((u_expr_depth)))) = ((((alir_addsub(u_expr_depth, (int64_t)1, 1LL))))));
alir_baris = 3859;
if ((alir_baris = 3859, ((((u_cap_depth) == (0LL)))))) {
alir_baris = 3860;
(void)(((((u_cap_top)))) = ((((0LL)))));
}
alir_baris = 3862;
return ((((0LL))));
    return 0;
}

int64_t u_counter_step(void) {
alir_baris = 3870;
int64_t u_k = 0;
alir_baris = 3871;
int64_t u_s = 0;
alir_baris = 3872;
if ((alir_baris = 3872, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 3873;
return ((((0LL))));
}
alir_baris = 3875;
if ((alir_baris = 3875, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (4LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (5LL)))))) {
alir_baris = 3876;
return ((((0LL))));
}
alir_baris = 3878;
if ((alir_baris = 3878, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))) || (((u_tval[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]) != (1LL))) || (((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 3879;
return ((((0LL))));
}
alir_baris = 3881;
if ((alir_baris = 3881, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)))))) {
alir_baris = 3882;
return ((((0LL))));
}
alir_baris = 3884;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_tpos))))))))));
alir_baris = 3885;
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
alir_baris = 3886;
while ((alir_baris = 3886, ((((u_k >= 0LL)))))) {
alir_baris = 3887;
if ((alir_baris = 3887, ((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]) == (1LL)) && ((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s)))))) {
alir_baris = 3888;
if ((alir_baris = 3888, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (4LL)))))) {
alir_baris = 3889;
if ((alir_baris = 3889, ((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (1LL)))))) {
alir_baris = 3890;
return ((((0LL))));
}
alir_baris = 3892;
if ((alir_baris = 3892, ((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL)) && ((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))]) == (9223372036854775807LL)))))) {
alir_baris = 3893;
return ((((0LL))));
}
alir_baris = 3895;
return ((((1LL))));
}
alir_baris = 3897;
if ((alir_baris = 3897, ((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (0LL)))))) {
alir_baris = 3898;
return ((((0LL))));
}
alir_baris = 3900;
return ((((1LL))));
}
alir_baris = 3902;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 3904;
return ((((0LL))));
    return 0;
}

int64_t u_emit_stmt(void) {
alir_baris = 3907;
int64_t u_k = 0;
alir_baris = 3908;
int64_t u_lhs_type = 0;
alir_baris = 3909;
int64_t u_lhs_tok = 0;
alir_baris = 3910;
int64_t u_rhs_start = 0;
alir_baris = 3911;
int64_t u_plain_lhs = 0;
alir_baris = 3912;
int64_t u_step = 0;
alir_baris = 3913;
int64_t u_saved_fast = 0;
alir_baris = 3914;
int64_t u_ln = 0;
alir_baris = 3915;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 3916;
if ((alir_baris = 3916, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 3917;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_baris = ")))))))))));
alir_baris = 3918;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 3919;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 3921;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 3922;
if ((alir_baris = 3922, ((((u_k) == (30LL)))))) {
alir_baris = 3923;
(void)(((((u_emit_state_decl(((((0LL))))))))));
alir_baris = 3924;
return ((((0LL))));
}
alir_baris = 3926;
if ((alir_baris = 3926, ((((u_k) == (32LL)))))) {
alir_baris = 3927;
(void)(((((u_emit_if())))));
alir_baris = 3928;
return ((((0LL))));
}
alir_baris = 3930;
if ((alir_baris = 3930, ((((u_k) == (34LL)))))) {
alir_baris = 3931;
(void)(((((u_emit_while())))));
alir_baris = 3932;
return ((((0LL))));
}
alir_baris = 3934;
if ((alir_baris = 3934, ((((u_k) == (35LL)))))) {
alir_baris = 3935;
(void)(((((u_advance())))));
alir_baris = 3936;
(void)(((((u_outs(((((((int64_t)(intptr_t)"return ")))))))))));
alir_baris = 3937;
(void)(((((u_emit_expr())))));
alir_baris = 3938;
if ((alir_baris = 3938, ((((u_last_type) != (u_cur_ret)))))) {
alir_baris = 3939;
(void)(((((u_fail(((((((int64_t)(intptr_t)"return type mismatch\n")))))))))));
}
alir_baris = 3941;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 3942;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 3943;
return ((((0LL))));
}
alir_baris = 3945;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(void)(")))))))))));
alir_baris = 3946;
(void)(((((u_emit_expr())))));
alir_baris = 3947;
(void)(((((u_lhs_type)))) = ((((u_last_type)))));
alir_baris = 3948;
(void)(((((u_plain_lhs)))) = ((((0LL)))));
alir_baris = 3949;
if ((alir_baris = 3949, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)))))) {
alir_baris = 3950;
if ((alir_baris = 3950, ((((u_last_plain_name >= 0LL)) && ((u_lhs_type) == (1LL)) && ({ int64_t alir_e118_0 = (int64_t)(intptr_t)((u_lookup_sym(((((u_last_plain_name))))))); int64_t alir_e118_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e118_r = (alir_e118_0  == alir_e118_1); alir_e118_r; }))))) {
alir_baris = 3951;
(void)(((((u_plain_lhs)))) = ((((1LL)))));
alir_baris = 3952;
(void)(((((u_lhs_tok)))) = ((((u_last_plain_name)))));
}
alir_baris = 3954;
(void)(((((u_advance())))));
alir_baris = 3955;
if ((alir_baris = 3955, ((((u_last_lvalue) == (0LL)))))) {
alir_baris = 3956;
(void)(((((u_fail(((((((int64_t)(intptr_t)"invalid assignment target\n")))))))))));
}
alir_baris = 3958;
if ((alir_baris = 3958, ((({ int64_t alir_e119_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_lhs_type))))))); int64_t alir_e119_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e119_r = (alir_e119_0  == alir_e119_1); alir_e119_r; }))))) {
alir_baris = 3959;
(void)(((((u_fail(((((((int64_t)(intptr_t)"cannot assign to an array\n")))))))))));
}
alir_baris = 3961;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 3962;
(void)(((((u_rhs_start)))) = ((((u_tpos)))));
alir_baris = 3963;
(void)(((((u_step)))) = ((((0LL)))));
alir_baris = 3964;
if ((alir_baris = 3964, ((((u_plain_lhs) == (1LL)))))) {
alir_baris = 3965;
(void)(((((u_step)))) = ((((u_counter_step())))));
}
alir_baris = 3967;
if ((alir_baris = 3967, ((((u_step) == (1LL)))))) {
alir_baris = 3968;
(void)(((((u_saved_fast)))) = ((((u_fast_mode)))));
alir_baris = 3969;
(void)(((((u_fast_mode)))) = ((((1LL)))));
alir_baris = 3970;
(void)(((((u_emit_expr())))));
alir_baris = 3971;
(void)(((((u_fast_mode)))) = ((((u_saved_fast)))));
} else {
alir_baris = 3973;
(void)(((((u_emit_expr())))));
}
alir_baris = 3975;
if ((alir_baris = 3975, ((((u_last_type) != (u_lhs_type)))))) {
alir_baris = 3976;
(void)(((((u_fail(((((((int64_t)(intptr_t)"assignment type mismatch\n")))))))))));
}
alir_baris = 3978;
if ((alir_baris = 3978, ((((u_plain_lhs) == (1LL)))))) {
alir_baris = 3979;
if ((alir_baris = 3979, ((({ int64_t alir_e120_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_rhs_start)))), ((((25LL))))))); int64_t alir_e120_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e120_r = (alir_e120_0  == alir_e120_1); alir_e120_r; }))))) {
alir_baris = 3980;
(void)(((((u_rng_set(((((u_lhs_tok)))), ((((u_rng_last))))))))));
} else {
alir_baris = 3982;
(void)(((((u_rng_unset(((((u_lhs_tok))))))))));
}
alir_baris = 3984;
(void)(((((u_lp_drop(((((u_lhs_tok))))))))));
}
}
alir_baris = 3987;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 3988;
(void)(((((u_outs(((((((int64_t)(intptr_t)");\n")))))))))));
alir_baris = 3989;
return ((((0LL))));
    return 0;
}

int64_t u_emit_block_body(void) {
alir_baris = 3992;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 3993;
(void)(((((u_enter_scope())))));
alir_baris = 3994;
while ((alir_baris = 3994, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 3995;
(void)(((((u_emit_stmt())))));
}
alir_baris = 3997;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 3998;
(void)(((((u_leave_scope())))));
alir_baris = 3999;
return ((((0LL))));
    return 0;
}

int64_t u_emit_if(void) {
alir_baris = 4002;
int64_t u_is_const = 0;
alir_baris = 4003;
int64_t u_cval = 0;
alir_baris = 4004;
int64_t u_p = 0;
alir_baris = 4005;
int64_t u_ln = 0;
alir_baris = 4006;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 4007;
(void)(((((u_advance())))));
alir_baris = 4008;
(void)(((((u_expect(((((18LL))))))))));
alir_baris = 4009;
(void)(((((u_is_const)))) = ((((0LL)))));
alir_baris = 4010;
(void)(((((u_cval)))) = ((((0LL)))));
alir_baris = 4011;
(void)(((((u_cc_ok)))) = ((((1LL)))));
alir_baris = 4012;
(void)(((((u_p)))) = ((((u_cc_expr(((((u_tpos))))))))));
alir_baris = 4013;
if ((alir_baris = 4013, ((((u_cc_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 4014;
(void)(((((u_is_const)))) = ((((1LL)))));
alir_baris = 4015;
(void)(((((u_cval)))) = ((((u_cc_val)))));
}
alir_baris = 4017;
if ((alir_baris = 4017, ((((u_is_const) == (1LL)))))) {
alir_baris = 4018;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
alir_baris = 4019;
(void)(((((u_emit_expr())))));
alir_baris = 4020;
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"if condition must be int or bool\n")))))))))));
alir_baris = 4021;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4022;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
alir_baris = 4023;
if ((alir_baris = 4023, ((((u_cval) != (0LL)))))) {
alir_baris = 4024;
(void)(((((u_outs(((((((int64_t)(intptr_t)"{\n")))))))))));
alir_baris = 4025;
(void)(((((u_emit_block_body())))));
alir_baris = 4026;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
alir_baris = 4027;
if ((alir_baris = 4027, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL)))))) {
alir_baris = 4028;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
alir_baris = 4029;
(void)(((((u_advance())))));
alir_baris = 4030;
if ((alir_baris = 4030, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL)))))) {
alir_baris = 4031;
(void)(((((u_emit_if())))));
} else {
alir_baris = 4033;
(void)(((((u_emit_block_body())))));
}
alir_baris = 4035;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
}
} else {
alir_baris = 4038;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
alir_baris = 4039;
(void)(((((u_emit_block_body())))));
alir_baris = 4040;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
alir_baris = 4042;
(void)(((((u_rng_clear())))));
alir_baris = 4043;
if ((alir_baris = 4043, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL)))))) {
alir_baris = 4044;
(void)(((((u_advance())))));
alir_baris = 4045;
if ((alir_baris = 4045, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL)))))) {
alir_baris = 4046;
(void)(((((u_emit_if())))));
} else {
alir_baris = 4048;
(void)(((((u_outs(((((((int64_t)(intptr_t)"{\n")))))))))));
alir_baris = 4049;
(void)(((((u_emit_block_body())))));
alir_baris = 4050;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
}
}
}
alir_baris = 4054;
(void)(((((u_rng_clear())))));
alir_baris = 4055;
return ((((0LL))));
}
alir_baris = 4057;
(void)(((((u_outs(((((((int64_t)(intptr_t)"if (")))))))))));
alir_baris = 4058;
if ((alir_baris = 4058, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4059;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(alir_baris = ")))))))))));
alir_baris = 4060;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 4061;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
}
alir_baris = 4063;
(void)(((((u_emit_expr())))));
alir_baris = 4064;
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"if condition must be int or bool\n")))))))))));
alir_baris = 4065;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4066;
if ((alir_baris = 4066, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4067;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
}
alir_baris = 4069;
(void)(((((u_outs(((((((int64_t)(intptr_t)") {\n")))))))))));
alir_baris = 4070;
(void)(((((u_emit_block_body())))));
alir_baris = 4071;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}")))))))))));
alir_baris = 4073;
(void)(((((u_rng_clear())))));
alir_baris = 4074;
if ((alir_baris = 4074, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL)))))) {
alir_baris = 4075;
(void)(((((u_advance())))));
alir_baris = 4076;
if ((alir_baris = 4076, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL)))))) {
alir_baris = 4077;
(void)(((((u_outs(((((((int64_t)(intptr_t)" else ")))))))))));
alir_baris = 4078;
(void)(((((u_emit_if())))));
} else {
alir_baris = 4080;
(void)(((((u_outs(((((((int64_t)(intptr_t)" else {\n")))))))))));
alir_baris = 4081;
(void)(((((u_emit_block_body())))));
alir_baris = 4082;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}")))))))))));
}
}
alir_baris = 4085;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\n")))))))))));
alir_baris = 4086;
(void)(((((u_rng_clear())))));
alir_baris = 4087;
return ((((0LL))));
    return 0;
}

int64_t u_emit_while(void) {
alir_baris = 4090;
int64_t u_pushed = 0;
alir_baris = 4091;
int64_t u_guarded = 0;
alir_baris = 4092;
int64_t u_ln = 0;
alir_baris = 4093;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 4094;
(void)(((((u_pushed)))) = ((((u_lp_enter())))));
alir_baris = 4095;
(void)(((((u_guarded)))) = ((((u_lp_guard_push())))));
alir_baris = 4098;
(void)(((((u_rng_clear())))));
alir_baris = 4099;
(void)(((((u_advance())))));
alir_baris = 4100;
(void)(((((u_expect(((((18LL))))))))));
alir_baris = 4101;
(void)(((((u_outs(((((((int64_t)(intptr_t)"while (")))))))))));
alir_baris = 4102;
if ((alir_baris = 4102, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4103;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(alir_baris = ")))))))))));
alir_baris = 4104;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 4105;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
}
alir_baris = 4107;
(void)(((((u_emit_expr())))));
alir_baris = 4108;
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"while condition must be int or bool\n")))))))))));
alir_baris = 4109;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4110;
if ((alir_baris = 4110, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4111;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
}
alir_baris = 4113;
(void)(((((u_outs(((((((int64_t)(intptr_t)") {\n")))))))))));
alir_baris = 4114;
if ((alir_baris = 4114, ((((u_guarded) == (1LL)) && ((u_lp_count > 0LL)))))) {
alir_baris = 4115;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
}
alir_baris = 4117;
(void)(((((u_rng_clear())))));
alir_baris = 4118;
(void)(((((u_emit_block_body())))));
alir_baris = 4119;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
alir_baris = 4120;
if ((alir_baris = 4120, ((((u_pushed) == (1LL)))))) {
alir_baris = 4121;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
}
alir_baris = 4123;
(void)(((((u_rng_clear())))));
alir_baris = 4124;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_reset(void) {
alir_baris = 4128;
(void)(((((u_itgt_len)))) = ((((0LL)))));
alir_baris = 4129;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_char(int64_t u_c) {
    (void)u_c;
alir_baris = 4133;
if ((alir_baris = 4133, ((((u_itgt_len >= 8192LL)))))) {
alir_baris = 4134;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer target too large\n")))))))))));
}
alir_baris = 4136;
(void)(((((u_itgt[alir_idx((int64_t)(((((u_itgt_len))))), (int64_t)(sizeof(u_itgt)/sizeof(u_itgt[0])))])))) = ((((u_c)))));
alir_baris = 4137;
(void)(((((u_itgt_len)))) = ((((alir_addsub(u_itgt_len, (int64_t)0, 1LL))))));
alir_baris = 4138;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_text(int64_t u_s) {
    (void)u_s;
alir_baris = 4142;
int64_t u_k = 0;
alir_baris = 4143;
int64_t u_len = 0;
alir_baris = 4144;
int64_t u_c = 0;
alir_baris = 4145;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4146;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 4147;
while ((alir_baris = 4147, ((((u_k < u_len)))))) {
alir_baris = 4148;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
alir_baris = 4149;
(void)(((((u_itgt_char(((((u_c))))))))));
alir_baris = 4150;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4152;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_raw(int64_t u_idx) {
    (void)u_idx;
alir_baris = 4156;
int64_t u_k = 0;
alir_baris = 4157;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4158;
while ((alir_baris = 4158, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 4159;
(void)(((((u_itgt_char(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 4160;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4162;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_tok(int64_t u_idx) {
    (void)u_idx;
alir_baris = 4166;
(void)(((((u_itgt_char(((((117LL))))))))));
alir_baris = 4167;
(void)(((((u_itgt_char(((((95LL))))))))));
alir_baris = 4168;
(void)(((((u_itgt_raw(((((u_idx))))))))));
alir_baris = 4169;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_num(int64_t u_value) {
    (void)u_value;
alir_baris = 4173;
int64_t u_d[32LL] = {0};
alir_baris = 4174;
int64_t u_cnt = 0;
alir_baris = 4175;
(void)(((((u_cnt)))) = ((((0LL)))));
alir_baris = 4176;
if ((alir_baris = 4176, ((((u_value) == (0LL)))))) {
alir_baris = 4177;
(void)(((((u_itgt_char(((((48LL))))))))));
alir_baris = 4178;
return ((((0LL))));
}
alir_baris = 4180;
while ((alir_baris = 4180, ((((u_value > 0LL)))))) {
alir_baris = 4181;
(void)(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))])))) = ((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL))))))))))));
alir_baris = 4182;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
alir_baris = 4183;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 4185;
while ((alir_baris = 4185, ((((u_cnt > 0LL)))))) {
alir_baris = 4186;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
alir_baris = 4187;
(void)(((((u_itgt_char(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
alir_baris = 4189;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_emit(void) {
alir_baris = 4193;
int64_t u_k = 0;
alir_baris = 4194;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4195;
while ((alir_baris = 4195, ((((u_k < u_itgt_len)))))) {
alir_baris = 4196;
(void)(((((u_outc(((((u_itgt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_itgt)/sizeof(u_itgt[0])))]))))))))));
alir_baris = 4197;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4199;
return ((((0LL))));
    return 0;
}

int64_t u_init_value(int64_t u_ty) {
    (void)u_ty;
alir_baris = 4203;
int64_t u_sid = 0;
alir_baris = 4204;
int64_t u_fields = 0;
alir_baris = 4205;
int64_t u_k = 0;
alir_baris = 4206;
int64_t u_saved = 0;
alir_baris = 4207;
int64_t u_fslot = 0;
alir_baris = 4208;
int64_t u_more = 0;
alir_baris = 4209;
if ((alir_baris = 4209, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4210;
if ((alir_baris = 4210, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4211;
(void)(((((u_sid)))) = ((((alir_addsub(u_ty, (int64_t)1, 100LL))))));
alir_baris = 4212;
(void)(((((u_fields)))) = ((((u_st_field_n[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))));
alir_baris = 4213;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4214;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4215;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4216;
if ((alir_baris = 4216, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4217;
(void)(((((u_more)))) = ((((0LL)))));
}
alir_baris = 4219;
while ((alir_baris = 4219, ((((u_more) == (1LL)))))) {
alir_baris = 4220;
if ((alir_baris = 4220, ((((u_k >= u_fields)))))) {
alir_baris = 4221;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many initializers for struct\n")))))))))));
}
alir_baris = 4223;
(void)(((((u_saved)))) = ((((u_itgt_len)))));
alir_baris = 4224;
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)".alir_f_")))))))))));
alir_baris = 4225;
(void)(((((u_itgt_raw(((((u_st_field_tok[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_sid, (int64_t)0, 32LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))]))))))))));
alir_baris = 4226;
(void)(((((u_fslot)))) = ((((alir_addsub(alir_muldivmod(u_sid, (int64_t)0, 32LL), (int64_t)0, u_k))))));
alir_baris = 4227;
(void)(((((u_init_value(((((u_st_field_ty[alir_idx((int64_t)(((((u_fslot))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))]))))))))));
alir_baris = 4228;
(void)(((((u_itgt_len)))) = ((((u_saved)))));
alir_baris = 4229;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
alir_baris = 4230;
if ((alir_baris = 4230, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4231;
(void)(((((u_advance())))));
alir_baris = 4232;
if ((alir_baris = 4232, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4233;
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
alir_baris = 4236;
(void)(((((u_more)))) = ((((0LL)))));
}
}
alir_baris = 4239;
(void)(((((u_expect(((((21LL))))))))));
} else {
alir_baris = 4241;
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}
} else {
alir_baris = 4244;
(void)(((((u_itgt_emit())))));
alir_baris = 4245;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 4246;
(void)(((((u_emit_expr())))));
alir_baris = 4247;
if ((alir_baris = 4247, ((((u_last_type) != (u_ty)))))) {
alir_baris = 4248;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
alir_baris = 4250;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4252;
return ((((0LL))));
    return 0;
}

int64_t u_init_array(int64_t u_ty, int64_t u_size) {
    (void)u_ty;
    (void)u_size;
alir_baris = 4256;
int64_t u_k = 0;
alir_baris = 4257;
int64_t u_saved = 0;
alir_baris = 4258;
int64_t u_elem = 0;
alir_baris = 4259;
int64_t u_more = 0;
alir_baris = 4260;
(void)(((((u_elem)))) = ((((u_array_element_type(((((u_ty))))))))));
alir_baris = 4261;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4262;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4263;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4264;
if ((alir_baris = 4264, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4265;
(void)(((((u_more)))) = ((((0LL)))));
}
alir_baris = 4267;
while ((alir_baris = 4267, ((((u_more) == (1LL)))))) {
alir_baris = 4268;
if ((alir_baris = 4268, ((((u_k >= u_size)))))) {
alir_baris = 4269;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many initializers for array\n")))))))))));
}
alir_baris = 4271;
(void)(((((u_saved)))) = ((((u_itgt_len)))));
alir_baris = 4272;
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)"[")))))))))));
alir_baris = 4273;
(void)(((((u_itgt_num(((((u_k))))))))));
alir_baris = 4274;
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)"]")))))))))));
alir_baris = 4275;
(void)(((((u_init_value(((((u_elem))))))))));
alir_baris = 4276;
(void)(((((u_itgt_len)))) = ((((u_saved)))));
alir_baris = 4277;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
alir_baris = 4278;
if ((alir_baris = 4278, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4279;
(void)(((((u_advance())))));
alir_baris = 4280;
if ((alir_baris = 4280, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4281;
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
alir_baris = 4284;
(void)(((((u_more)))) = ((((0LL)))));
}
}
alir_baris = 4287;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 4288;
return ((((0LL))));
    return 0;
}

int64_t u_emit_state_decl(int64_t u_top) {
    (void)u_top;
alir_baris = 4292;
int64_t u_name_idx = 0;
alir_baris = 4293;
int64_t u_size_val = 0;
alir_baris = 4294;
int64_t u_ty = 0;
alir_baris = 4295;
int64_t u_base_ty = 0;
alir_baris = 4296;
int64_t u_has_list = 0;
alir_baris = 4297;
int64_t u_init_start = 0;
alir_baris = 4298;
(void)(((((u_advance())))));
alir_baris = 4299;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4300;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4301;
(void)(((((u_expect(((((26LL))))))))));
alir_baris = 4302;
(void)(((((u_ty)))) = ((((u_parse_type())))));
alir_baris = 4303;
(void)(((((u_base_ty)))) = ((((u_ty)))));
alir_baris = 4304;
(void)(((((u_size_val)))) = ((((0LL)))));
alir_baris = 4305;
if ((alir_baris = 4305, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL)))))) {
alir_baris = 4306;
if ((alir_baris = 4306, ((((u_base_ty) == (1LL)))))) {
alir_baris = 4307;
(void)(((((u_ty)))) = ((((3LL)))));
} else if ((alir_baris = 4308, ((((u_base_ty >= 100LL)) && ((u_base_ty < 200LL)))))) {
alir_baris = 4309;
(void)(((((u_ty)))) = ((((alir_addsub(200LL, (int64_t)0, u_base_ty))))));
} else {
alir_baris = 4311;
(void)(((((u_fail(((((((int64_t)(intptr_t)"arrays must hold int or struct\n")))))))))));
}

alir_baris = 4313;
(void)(((((u_advance())))));
alir_baris = 4314;
if ((alir_baris = 4314, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)))))) {
alir_baris = 4315;
if ((alir_baris = 4315, ((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))) || (((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))] <= 0LL)))))) {
alir_baris = 4316;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array size must be positive\n")))))))))));
}
alir_baris = 4318;
(void)(((((u_size_val)))) = ((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 4319;
(void)(((((u_advance())))));
alir_baris = 4320;
if ((alir_baris = 4320, ((((u_top) == (0LL)))))) {
alir_baris = 4321;
if ((alir_baris = 4321, ((((u_arr_count >= 256LL)))))) {
alir_baris = 4322;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arrays\n")))))))))));
}
alir_baris = 4324;
(void)(((((u_arr_idx[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))])))) = ((((u_name_idx)))));
alir_baris = 4325;
(void)(((((u_arr_size[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))])))) = ((((u_size_val)))));
alir_baris = 4326;
(void)(((((u_arr_count)))) = ((((alir_addsub(u_arr_count, (int64_t)0, 1LL))))));
}
} else {
alir_baris = 4329;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected array size\n")))))))))));
}
alir_baris = 4331;
(void)(((((u_expect(((((23LL))))))))));
}
alir_baris = 4333;
(void)(((((u_has_list)))) = ((((0LL)))));
alir_baris = 4334;
if ((alir_baris = 4334, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4335;
(void)(((((u_has_list)))) = ((((1LL)))));
}
alir_baris = 4337;
if ((alir_baris = 4337, ((((u_top) == (0LL)))))) {
alir_baris = 4338;
(void)(((((u_bind_sym(((((u_name_idx)))), ((((u_ty))))))))));
alir_baris = 4339;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 4340;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 4341;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 4342;
if ((alir_baris = 4342, ((({ int64_t alir_e121_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e121_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e121_r = (alir_e121_0  == alir_e121_1); alir_e121_r; }))))) {
alir_baris = 4343;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[")))))))))));
alir_baris = 4344;
(void)(((((u_outn(((((u_size_val))))))))));
alir_baris = 4345;
(void)(((((u_outs(((((((int64_t)(intptr_t)"] = {0}")))))))))));
} else if ((alir_baris = 4346, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4347;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = {0}")))))))))));
} else {
alir_baris = 4349;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = 0")))))))))));
}

alir_baris = 4351;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4353;
if ((alir_baris = 4353, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)))))) {
alir_baris = 4354;
if ((alir_baris = 4354, ((((u_top) == (1LL)))))) {
alir_baris = 4355;
(void)(((((u_last_name)))) = ((((u_name_idx)))));
alir_baris = 4356;
return ((((1LL))));
}
alir_baris = 4358;
(void)(((((u_advance())))));
alir_baris = 4359;
(void)(((((u_init_start)))) = ((((u_tpos)))));
alir_baris = 4360;
if ((alir_baris = 4360, ((((u_has_list) == (1LL)))))) {
alir_baris = 4361;
(void)(((((u_itgt_reset())))));
alir_baris = 4362;
(void)(((((u_itgt_tok(((((u_name_idx))))))))));
alir_baris = 4363;
if ((alir_baris = 4363, ((({ int64_t alir_e122_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e122_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e122_r = (alir_e122_0  == alir_e122_1); alir_e122_r; }))))) {
alir_baris = 4364;
(void)(((((u_init_array(((((u_ty)))), ((((u_size_val))))))))));
} else if ((alir_baris = 4365, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4366;
(void)(((((u_init_value(((((u_ty))))))))));
} else {
alir_baris = 4368;
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}

alir_baris = 4370;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4371;
return ((((0LL))));
}
alir_baris = 4373;
if ((alir_baris = 4373, ((({ int64_t alir_e123_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e123_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e123_r = (alir_e123_0  == alir_e123_1); alir_e123_r; }))))) {
alir_baris = 4374;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array initializer must be a list\n")))))))))));
}
alir_baris = 4376;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 4377;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 4378;
(void)(((((u_emit_expr())))));
alir_baris = 4379;
if ((alir_baris = 4379, ((((u_last_type) != (u_ty)))))) {
alir_baris = 4380;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
alir_baris = 4382;
if ((alir_baris = 4382, ((((u_ty) == (1LL)) && ((u_name_idx >= 0LL)))))) {
alir_baris = 4383;
if ((alir_baris = 4383, ((({ int64_t alir_e124_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_init_start)))), ((((25LL))))))); int64_t alir_e124_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e124_r = (alir_e124_0  == alir_e124_1); alir_e124_r; }))))) {
alir_baris = 4384;
(void)(((((u_rng_set(((((u_name_idx)))), ((((u_rng_last))))))))));
} else {
alir_baris = 4386;
(void)(((((u_rng_unset(((((u_name_idx))))))))));
}
}
alir_baris = 4389;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4390;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4391;
return ((((0LL))));
}
alir_baris = 4393;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4394;
return ((((0LL))));
    return 0;
}

int64_t u_emit_top_state(void) {
alir_baris = 4398;
int64_t u_has_init = 0;
alir_baris = 4399;
int64_t u_ty = 0;
alir_baris = 4400;
int64_t u_init_start = 0;
alir_baris = 4401;
int64_t u_ln = 0;
alir_baris = 4402;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 4403;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4404;
(void)(((((u_has_init)))) = ((((u_emit_state_decl(((((1LL))))))))));
alir_baris = 4405;
if ((alir_baris = 4405, ((((u_has_init) == (1LL)))))) {
alir_baris = 4406;
(void)(((((u_ty)))) = ((((u_lookup_sym(((((u_last_name))))))))));
alir_baris = 4407;
(void)(((((u_target)))) = ((((1LL)))));
alir_baris = 4408;
(void)(((((u_advance())))));
alir_baris = 4409;
if ((alir_baris = 4409, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4410;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_baris = ")))))))))));
alir_baris = 4411;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 4412;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4414;
if ((alir_baris = 4414, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4415;
(void)(((((u_itgt_reset())))));
alir_baris = 4416;
(void)(((((u_itgt_tok(((((u_last_name))))))))));
alir_baris = 4417;
if ((alir_baris = 4417, ((({ int64_t alir_e125_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e125_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e125_r = (alir_e125_0  == alir_e125_1); alir_e125_r; }))))) {
alir_baris = 4418;
(void)(((((({ int64_t alir_q126_0 = ((((u_ty)))); int64_t alir_q126_1 = ((((u_array_size_of(((((u_last_name))))))))); u_init_array(alir_q126_0, alir_q126_1); }))))));
} else if ((alir_baris = 4419, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4420;
(void)(((((u_init_value(((((u_ty))))))))));
} else {
alir_baris = 4422;
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}

alir_baris = 4424;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4425;
return ((((0LL))));
}
alir_baris = 4427;
if ((alir_baris = 4427, ((({ int64_t alir_e127_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e127_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e127_r = (alir_e127_0  == alir_e127_1); alir_e127_r; }))))) {
alir_baris = 4428;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array initializer must be a list\n")))))))))));
}
alir_baris = 4430;
(void)(((((u_outtok(((((u_last_name))))))))));
alir_baris = 4431;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 4432;
(void)(((((u_init_start)))) = ((((u_tpos)))));
alir_baris = 4433;
(void)(((((u_emit_expr())))));
alir_baris = 4434;
if ((alir_baris = 4434, ((((u_last_type) != (u_ty)))))) {
alir_baris = 4435;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
alir_baris = 4437;
if ((alir_baris = 4437, ((((u_ty) == (1LL)) && ((u_last_name >= 0LL)))))) {
alir_baris = 4438;
if ((alir_baris = 4438, ((({ int64_t alir_e128_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_init_start)))), ((((25LL))))))); int64_t alir_e128_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e128_r = (alir_e128_0  == alir_e128_1); alir_e128_r; }))))) {
alir_baris = 4439;
(void)(((((u_rng_set(((((u_last_name)))), ((((u_rng_last))))))))));
} else {
alir_baris = 4441;
(void)(((((u_rng_unset(((((u_last_name))))))))));
}
}
alir_baris = 4444;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4445;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4447;
return ((((0LL))));
    return 0;
}

int64_t u_parse_signature(int64_t u_mode) {
    (void)u_mode;
alir_baris = 4451;
int64_t u_name_idx = 0;
alir_baris = 4452;
int64_t u_p_idx = 0;
alir_baris = 4453;
int64_t u_ty = 0;
alir_baris = 4454;
int64_t u_k = 0;
alir_baris = 4455;
(void)(((((u_advance())))));
alir_baris = 4456;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4457;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4458;
(void)(((((u_expect(((((18LL))))))))));
alir_baris = 4459;
(void)(((((u_param_count)))) = ((((0LL)))));
alir_baris = 4460;
if ((alir_baris = 4460, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 4461;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4462;
while ((alir_baris = 4462, ((((u_more) == (1LL)))))) {
alir_baris = 4463;
if ((alir_baris = 4463, ((((u_param_count >= 16LL)))))) {
alir_baris = 4464;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many parameters\n")))))))))));
}
alir_baris = 4466;
(void)(((((u_p_idx)))) = ((((u_tpos)))));
alir_baris = 4467;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4468;
(void)(((((u_ty)))) = ((((1LL)))));
alir_baris = 4469;
if ((alir_baris = 4469, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (26LL)))))) {
alir_baris = 4470;
(void)(((((u_advance())))));
alir_baris = 4471;
(void)(((((u_ty)))) = ((((u_parse_type())))));
}
alir_baris = 4473;
(void)(((((u_sig_pt[alir_idx((int64_t)(((((u_param_count))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))])))) = ((((u_ty)))));
alir_baris = 4474;
(void)(((((u_params[alir_idx((int64_t)(((((u_param_count))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))])))) = ((((u_p_idx)))));
alir_baris = 4475;
(void)(((((u_param_count)))) = ((((alir_addsub(u_param_count, (int64_t)0, 1LL))))));
alir_baris = 4476;
if ((alir_baris = 4476, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4477;
(void)(((((u_advance())))));
} else {
alir_baris = 4479;
(void)(((((u_more)))) = ((((0LL)))));
}
}
}
alir_baris = 4483;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4484;
(void)(((((u_sig_ret)))) = ((((1LL)))));
alir_baris = 4485;
if ((alir_baris = 4485, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (28LL)))))) {
alir_baris = 4486;
(void)(((((u_advance())))));
alir_baris = 4487;
(void)(((((u_sig_ret)))) = ((((u_parse_type())))));
}
alir_baris = 4489;
if ((alir_baris = 4489, ((((u_mode) == (2LL)))))) {
alir_baris = 4490;
(void)(((((u_outs(((((((int64_t)(intptr_t)"extern ")))))))))));
}
alir_baris = 4492;
(void)(((((u_emit_c_type(((((u_sig_ret))))))))));
alir_baris = 4493;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 4494;
if ((alir_baris = 4494, ((((u_mode) == (2LL)))))) {
alir_baris = 4495;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ext_")))))))))));
}
alir_baris = 4497;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 4498;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(")))))))))));
alir_baris = 4499;
if ((alir_baris = 4499, ((((u_param_count) == (0LL)))))) {
alir_baris = 4500;
(void)(((((u_outs(((((((int64_t)(intptr_t)"void")))))))))));
} else {
alir_baris = 4502;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4503;
while ((alir_baris = 4503, ((((u_k < u_param_count)))))) {
alir_baris = 4504;
if ((alir_baris = 4504, ((((u_k > 0LL)))))) {
alir_baris = 4505;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
}
alir_baris = 4507;
(void)(((((u_emit_c_type(((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))))))));
alir_baris = 4508;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 4509;
(void)(((((u_outtok(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))]))))))))));
alir_baris = 4510;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
}
alir_baris = 4513;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 4514;
if ((alir_baris = 4514, ((((u_mode) == (2LL)))))) {
alir_baris = 4515;
(void)(((((u_sig_extern)))) = ((((1LL)))));
alir_baris = 4516;
(void)(((((u_fn_register(((((u_name_idx)))), ((((u_sig_ret)))), ((((u_param_count))))))))));
alir_baris = 4517;
(void)(((((u_outs(((((((int64_t)(intptr_t)" __asm__(\"")))))))))));
alir_baris = 4518;
(void)(((((u_outraw(((((u_name_idx))))))))));
alir_baris = 4519;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\");\n")))))))))));
} else if ((alir_baris = 4520, ((((u_mode) == (1LL)))))) {
alir_baris = 4521;
(void)(((((u_sig_extern)))) = ((((0LL)))));
alir_baris = 4522;
(void)(((((u_fn_register(((((u_name_idx)))), ((((u_sig_ret)))), ((((u_param_count))))))))));
alir_baris = 4523;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
} else {
alir_baris = 4525;
(void)(((((u_outs(((((((int64_t)(intptr_t)" {\n")))))))))));
}

alir_baris = 4527;
return ((((0LL))));
    return 0;
}

int64_t u_emit_function(void) {
alir_baris = 4530;
int64_t u_k = 0;
alir_baris = 4531;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4532;
(void)(((((u_parse_signature(((((0LL))))))))));
alir_baris = 4533;
(void)(((((u_rng_clear())))));
alir_baris = 4534;
(void)(((((u_lp_count)))) = ((((0LL)))));
alir_baris = 4535;
(void)(((((u_cur_ret)))) = ((((u_sig_ret)))));
alir_baris = 4536;
(void)(((((u_enter_scope())))));
alir_baris = 4537;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4538;
while ((alir_baris = 4538, ((((u_k < u_param_count)))))) {
alir_baris = 4539;
(void)(((((u_bind_sym(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))])))), ((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))))))));
alir_baris = 4540;
(void)(((((u_outs(((((((int64_t)(intptr_t)"    (void)")))))))))));
alir_baris = 4541;
(void)(((((u_outtok(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))]))))))))));
alir_baris = 4542;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4543;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4545;
(void)(((((u_emit_block_body())))));
alir_baris = 4546;
(void)(((((u_outs(((((((int64_t)(intptr_t)"    return ")))))))))));
alir_baris = 4547;
if ((alir_baris = 4547, ((((u_sig_ret >= 100LL)) && ((u_sig_ret < 200LL)))))) {
alir_baris = 4548;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 4549;
(void)(((((u_emit_c_type(((((u_sig_ret))))))))));
alir_baris = 4550;
(void)(((((u_outs(((((((int64_t)(intptr_t)"){0}")))))))))));
} else {
alir_baris = 4552;
(void)(((((u_outs(((((((int64_t)(intptr_t)"0")))))))))));
}
alir_baris = 4554;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n}\n\n")))))))))));
alir_baris = 4555;
(void)(((((u_leave_scope())))));
alir_baris = 4556;
(void)(((((u_rng_clear())))));
alir_baris = 4557;
(void)(((((u_lp_count)))) = ((((0LL)))));
alir_baris = 4558;
(void)(((((u_cur_ret)))) = ((((1LL)))));
alir_baris = 4559;
return ((((0LL))));
    return 0;
}

int64_t u_scan_enums(void) {
alir_baris = 4562;
int64_t u_depth = 0;
alir_baris = 4563;
int64_t u_name_idx = 0;
alir_baris = 4564;
int64_t u_var_idx = 0;
alir_baris = 4565;
int64_t u_more = 0;
alir_baris = 4566;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4567;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4568;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 4569;
while ((alir_baris = 4569, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4570;
if ((alir_baris = 4570, ((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (42LL)))))) {
alir_baris = 4571;
(void)(((((u_advance())))));
alir_baris = 4572;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4573;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4574;
if ((alir_baris = 4574, (((({ int64_t alir_c129_0 = (u_enum_slot(((((u_name_idx)))))); int64_t alir_c129_1 = (0LL); (alir_c129_0  >= alir_c129_1); })))))) {
alir_baris = 4575;
(void)(((((u_fail(((((((int64_t)(intptr_t)"type already declared\n")))))))))));
}
alir_baris = 4577;
if ((alir_baris = 4577, ((((u_en_count >= 64LL)))))) {
alir_baris = 4578;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many enum types\n")))))))))));
}
alir_baris = 4580;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4581;
(void)(((((u_en_name[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_name)/sizeof(u_en_name[0])))])))) = ((((u_name_idx)))));
alir_baris = 4582;
(void)(((((u_en_pos[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_pos)/sizeof(u_en_pos[0])))])))) = ((((u_name_idx)))));
alir_baris = 4583;
(void)(((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))) = ((((0LL)))));
alir_baris = 4584;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4585;
while ((alir_baris = 4585, ((((u_more) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 4586;
(void)(((((u_var_idx)))) = ((((u_tpos)))));
alir_baris = 4587;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4588;
if ((alir_baris = 4588, (((({ int64_t alir_c130_0 = (u_enum_variant_slot(((((u_en_count)))), ((((u_var_idx)))))); int64_t alir_c130_1 = (0LL); (alir_c130_0  >= alir_c130_1); })))))) {
alir_baris = 4589;
(void)(((((u_fail(((((((int64_t)(intptr_t)"variant already declared\n")))))))))));
}
alir_baris = 4591;
if ((alir_baris = 4591, (((({ int64_t alir_c131_0 = (u_variant_enum(((((u_var_idx)))))); int64_t alir_c131_1 = (0LL); (alir_c131_0  >= alir_c131_1); })))))) {
alir_baris = 4592;
(void)(((((u_fail(((((((int64_t)(intptr_t)"variant already declared\n")))))))))));
}
alir_baris = 4594;
if ((alir_baris = 4594, ((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))] >= 32LL)))))) {
alir_baris = 4595;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many variants in enum\n")))))))))));
}
alir_baris = 4597;
(void)(((((u_en_var_tok[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_en_count, (int64_t)0, 32LL), (int64_t)0, u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))))), (int64_t)(sizeof(u_en_var_tok)/sizeof(u_en_var_tok[0])))])))) = ((((u_var_idx)))));
alir_baris = 4598;
(void)(((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))) = ((((alir_addsub(u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))], (int64_t)0, 1LL))))));
alir_baris = 4599;
if ((alir_baris = 4599, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4600;
(void)(((((u_advance())))));
alir_baris = 4601;
if ((alir_baris = 4601, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4602;
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
alir_baris = 4605;
(void)(((((u_more)))) = ((((0LL)))));
}
}
alir_baris = 4608;
if ((alir_baris = 4608, ((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))]) == (0LL)))))) {
alir_baris = 4609;
(void)(((((u_fail(((((((int64_t)(intptr_t)"enum must have at least one variant\n")))))))))));
}
alir_baris = 4611;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 4612;
if ((alir_baris = 4612, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 4613;
(void)(((((u_advance())))));
}
alir_baris = 4615;
(void)(((((u_en_count)))) = ((((alir_addsub(u_en_count, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4616, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4617;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 4618;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4619, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4620;
if ((alir_baris = 4620, ((((u_depth > 0LL)))))) {
alir_baris = 4621;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
alir_baris = 4623;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4625;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
alir_baris = 4628;
return ((((0LL))));
    return 0;
}

int64_t u_scan_structs(void) {
alir_baris = 4632;
int64_t u_depth = 0;
alir_baris = 4633;
int64_t u_name_idx = 0;
alir_baris = 4634;
int64_t u_field_idx = 0;
alir_baris = 4635;
int64_t u_ty = 0;
alir_baris = 4636;
int64_t u_fslot = 0;
alir_baris = 4637;
int64_t u_base = 0;
alir_baris = 4638;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4639;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4640;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 4641;
while ((alir_baris = 4641, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4642;
if ((alir_baris = 4642, ((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (40LL)))))) {
alir_baris = 4643;
(void)(((((u_advance())))));
alir_baris = 4644;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4645;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4646;
if ((alir_baris = 4646, (((({ int64_t alir_c132_0 = (u_struct_slot(((((u_name_idx)))))); int64_t alir_c132_1 = (0LL); (alir_c132_0  >= alir_c132_1); }))) || ((({ int64_t alir_c133_0 = (u_enum_slot(((((u_name_idx)))))); int64_t alir_c133_1 = (0LL); (alir_c133_0  >= alir_c133_1); })))))) {
alir_baris = 4647;
(void)(((((u_fail(((((((int64_t)(intptr_t)"type already declared\n")))))))))));
}
alir_baris = 4649;
if ((alir_baris = 4649, ((((u_st_count >= 64LL)))))) {
alir_baris = 4650;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many struct types\n")))))))))));
}
alir_baris = 4652;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4653;
(void)(((((u_outs(((((((int64_t)(intptr_t)"typedef struct alir_st_")))))))))));
alir_baris = 4654;
(void)(((((u_outraw(((((u_name_idx))))))))));
alir_baris = 4655;
(void)(((((u_outs(((((((int64_t)(intptr_t)" {\n")))))))))));
alir_baris = 4656;
(void)(((((u_st_name[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))])))) = ((((u_name_idx)))));
alir_baris = 4657;
(void)(((((u_st_pos[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_pos)/sizeof(u_st_pos[0])))])))) = ((((u_name_idx)))));
alir_baris = 4658;
(void)(((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))) = ((((0LL)))));
alir_baris = 4659;
while ((alir_baris = 4659, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 4660;
(void)(((((u_field_idx)))) = ((((u_tpos)))));
alir_baris = 4661;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4662;
(void)(((((u_fslot)))) = ((((u_struct_field_slot(((((u_st_count)))), ((((u_field_idx))))))))));
alir_baris = 4663;
if ((alir_baris = 4663, ((((u_fslot >= 0LL)))))) {
alir_baris = 4664;
(void)(((((u_fail(((((((int64_t)(intptr_t)"field already declared\n")))))))))));
}
alir_baris = 4666;
if ((alir_baris = 4666, ((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))] >= 32LL)))))) {
alir_baris = 4667;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many fields in struct\n")))))))))));
}
alir_baris = 4669;
(void)(((((u_expect(((((26LL))))))))));
alir_baris = 4670;
(void)(((((u_ty)))) = ((((u_parse_type())))));
alir_baris = 4671;
if ((alir_baris = 4671, ((((u_ty >= 100LL)) && ((alir_addsub(u_ty, (int64_t)1, 100LL)) == (u_st_count)))))) {
alir_baris = 4672;
(void)(((((u_fail(((((((int64_t)(intptr_t)"recursive struct field is not supported\n")))))))))));
}
alir_baris = 4674;
(void)(((((u_base)))) = ((((alir_addsub(alir_muldivmod(u_st_count, (int64_t)0, 32LL), (int64_t)0, u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]))))));
alir_baris = 4675;
(void)(((((u_st_field_tok[alir_idx((int64_t)(((((u_base))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))])))) = ((((u_field_idx)))));
alir_baris = 4676;
(void)(((((u_st_field_ty[alir_idx((int64_t)(((((u_base))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))])))) = ((((u_ty)))));
alir_baris = 4677;
(void)(((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))) = ((((alir_addsub(u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))], (int64_t)0, 1LL))))));
alir_baris = 4678;
(void)(((((u_outs(((((((int64_t)(intptr_t)"    ")))))))))));
alir_baris = 4679;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 4680;
(void)(((((u_outs(((((((int64_t)(intptr_t)" alir_f_")))))))))));
alir_baris = 4681;
(void)(((((u_outraw(((((u_field_idx))))))))));
alir_baris = 4682;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4683;
(void)(((((u_expect(((((25LL))))))))));
}
alir_baris = 4685;
if ((alir_baris = 4685, ((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]) == (0LL)))))) {
alir_baris = 4686;
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct must have at least one field\n")))))))))));
}
alir_baris = 4688;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 4689;
if ((alir_baris = 4689, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 4690;
(void)(((((u_advance())))));
}
alir_baris = 4692;
(void)(((((u_outs(((((((int64_t)(intptr_t)"} alir_st_")))))))))));
alir_baris = 4693;
(void)(((((u_outraw(((((u_name_idx))))))))));
alir_baris = 4694;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n\n")))))))))));
alir_baris = 4695;
(void)(((((u_st_count)))) = ((((alir_addsub(u_st_count, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4696, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4697;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 4698;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4699, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4700;
if ((alir_baris = 4700, ((((u_depth > 0LL)))))) {
alir_baris = 4701;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
alir_baris = 4703;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4705;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
alir_baris = 4708;
return ((((0LL))));
    return 0;
}

int64_t u_scan_prototypes(void) {
alir_baris = 4712;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4713;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4714;
(void)(((((u_scan_depth)))) = ((((0LL)))));
alir_baris = 4715;
while ((alir_baris = 4715, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4716;
if ((alir_baris = 4716, ((((u_scan_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (44LL)))))) {
alir_baris = 4717;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 4718;
if ((alir_baris = 4718, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (29LL)))))) {
alir_baris = 4719;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected fungsi after ekstern\n")))))))))));
}
alir_baris = 4721;
(void)(((((u_parse_signature(((((2LL))))))))));
} else if ((alir_baris = 4722, ((((u_scan_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (29LL)))))) {
alir_baris = 4723;
(void)(((((u_parse_signature(((((1LL))))))))));
} else if ((alir_baris = 4724, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4725;
(void)(((((u_scan_depth)))) = ((((alir_addsub(u_scan_depth, (int64_t)0, 1LL))))));
alir_baris = 4726;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4727, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4728;
(void)(((((u_scan_depth)))) = ((((alir_addsub(u_scan_depth, (int64_t)1, 1LL))))));
alir_baris = 4729;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4731;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}



}
alir_baris = 4734;
return ((((0LL))));
    return 0;
}

int64_t u_prescan_globals(void) {
alir_baris = 4738;
int64_t u_depth = 0;
alir_baris = 4739;
int64_t u_name_idx = 0;
alir_baris = 4740;
int64_t u_ty = 0;
alir_baris = 4741;
int64_t u_base_ty = 0;
alir_baris = 4742;
int64_t u_size_val = 0;
alir_baris = 4743;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4744;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4745;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 4746;
while ((alir_baris = 4746, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4747;
if ((alir_baris = 4747, ((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (30LL)))))) {
alir_baris = 4748;
(void)(((((u_advance())))));
alir_baris = 4749;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4750;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4751;
(void)(((((u_expect(((((26LL))))))))));
alir_baris = 4752;
(void)(((((u_ty)))) = ((((u_parse_type())))));
alir_baris = 4753;
(void)(((((u_base_ty)))) = ((((u_ty)))));
alir_baris = 4754;
(void)(((((u_size_val)))) = ((((0LL)))));
alir_baris = 4755;
if ((alir_baris = 4755, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL)))))) {
alir_baris = 4756;
if ((alir_baris = 4756, ((((u_base_ty) == (1LL)))))) {
alir_baris = 4757;
(void)(((((u_ty)))) = ((((3LL)))));
} else if ((alir_baris = 4758, ((((u_base_ty >= 100LL)) && ((u_base_ty < 200LL)))))) {
alir_baris = 4759;
(void)(((((u_ty)))) = ((((alir_addsub(200LL, (int64_t)0, u_base_ty))))));
} else {
alir_baris = 4761;
(void)(((((u_fail(((((((int64_t)(intptr_t)"arrays must hold int or struct\n")))))))))));
}

alir_baris = 4763;
(void)(((((u_advance())))));
alir_baris = 4764;
if ((alir_baris = 4764, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)))))) {
alir_baris = 4765;
if ((alir_baris = 4765, ((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))) || (((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))] <= 0LL)))))) {
alir_baris = 4766;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array size must be positive\n")))))))))));
}
alir_baris = 4768;
(void)(((((u_size_val)))) = ((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 4769;
(void)(((((u_advance())))));
} else {
alir_baris = 4771;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected array size\n")))))))))));
}
alir_baris = 4773;
(void)(((((u_expect(((((23LL))))))))));
}
alir_baris = 4775;
(void)(((((u_bind_sym(((((u_name_idx)))), ((((u_ty))))))))));
alir_baris = 4776;
if ((alir_baris = 4776, ((({ int64_t alir_e134_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e134_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e134_r = (alir_e134_0  == alir_e134_1); alir_e134_r; }))))) {
alir_baris = 4777;
if ((alir_baris = 4777, ((((u_arr_count >= 256LL)))))) {
alir_baris = 4778;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arrays\n")))))))))));
}
alir_baris = 4780;
(void)(((((u_arr_idx[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))])))) = ((((u_name_idx)))));
alir_baris = 4781;
(void)(((((u_arr_size[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))])))) = ((((u_size_val)))));
alir_baris = 4782;
(void)(((((u_arr_count)))) = ((((alir_addsub(u_arr_count, (int64_t)0, 1LL))))));
}
alir_baris = 4784;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 4785;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 4786;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 4787;
if ((alir_baris = 4787, ((({ int64_t alir_e135_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e135_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e135_r = (alir_e135_0  == alir_e135_1); alir_e135_r; }))))) {
alir_baris = 4788;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[")))))))))));
alir_baris = 4789;
(void)(((((u_outn(((((u_size_val))))))))));
alir_baris = 4790;
(void)(((((u_outs(((((((int64_t)(intptr_t)"]")))))))))));
}
alir_baris = 4792;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4793;
while ((alir_baris = 4793, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)))))) {
alir_baris = 4794;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
alir_baris = 4796;
if ((alir_baris = 4796, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 4797;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 4799, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4800;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 4801;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4802, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4803;
if ((alir_baris = 4803, ((((u_depth > 0LL)))))) {
alir_baris = 4804;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
alir_baris = 4806;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4808;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
alir_baris = 4811;
return ((((0LL))));
    return 0;
}

int64_t u_skip_struct(void) {
alir_baris = 4815;
int64_t u_depth = 0;
alir_baris = 4816;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 4817;
while ((alir_baris = 4817, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4818;
if ((alir_baris = 4818, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4819;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 4820;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4821, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4822;
if ((alir_baris = 4822, ((((u_depth <= 1LL)))))) {
alir_baris = 4823;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 4824;
if ((alir_baris = 4824, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 4825;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
alir_baris = 4827;
return ((((0LL))));
}
alir_baris = 4829;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
alir_baris = 4830;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4832;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}

}
alir_baris = 4835;
return ((((0LL))));
    return 0;
}

int64_t u_skip_extern_decl(void) {
alir_baris = 4839;
(void)(((((u_advance())))));
alir_baris = 4840;
(void)(((((u_expect(((((29LL))))))))));
alir_baris = 4841;
while ((alir_baris = 4841, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 4842;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
alir_baris = 4844;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4845;
return ((((0LL))));
    return 0;
}

int64_t u_valid_include(int64_t u_idx) {
    (void)u_idx;
alir_baris = 4849;
int64_t u_k = 0;
alir_baris = 4850;
int64_t u_c = 0;
alir_baris = 4851;
if ((alir_baris = 4851, ((((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]) == (0LL)))))) {
alir_baris = 4852;
return ((((0LL))));
}
alir_baris = 4854;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4855;
while ((alir_baris = 4855, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 4856;
(void)(((((u_c)))) = ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))));
alir_baris = 4857;
if ((alir_baris = 4857, ((((u_c <= 32LL))) || (((u_c > 126LL))) || (((u_c) == (62LL)))))) {
alir_baris = 4858;
return ((((0LL))));
}
alir_baris = 4860;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4862;
return ((((1LL))));
    return 0;
}

int64_t u_emit_program(void) {
alir_baris = 4866;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4867;
(void)(((((u_inc_count)))) = ((((0LL)))));
alir_baris = 4868;
while ((alir_baris = 4868, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4869;
if ((alir_baris = 4869, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (43LL)))))) {
alir_baris = 4870;
(void)(((((u_advance())))));
alir_baris = 4871;
if ((alir_baris = 4871, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (2LL)))))) {
alir_baris = 4872;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected header string after sertakan\n")))))))))));
}
alir_baris = 4874;
if ((alir_baris = 4874, ((({ int64_t alir_e136_0 = (int64_t)(intptr_t)((u_valid_include(((((u_tpos))))))); int64_t alir_e136_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e136_r = (alir_e136_0  == alir_e136_1); alir_e136_r; }))))) {
alir_baris = 4875;
(void)(((((u_fail(((((((int64_t)(intptr_t)"invalid include header for sertakan\n")))))))))));
}
alir_baris = 4877;
if ((alir_baris = 4877, ((((u_inc_count >= 64LL)))))) {
alir_baris = 4878;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many include headers\n")))))))))));
}
alir_baris = 4880;
(void)(((((u_inc_tok[alir_idx((int64_t)(((((u_inc_count))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))])))) = ((((u_tpos)))));
alir_baris = 4881;
(void)(((((u_inc_count)))) = ((((alir_addsub(u_inc_count, (int64_t)0, 1LL))))));
alir_baris = 4882;
(void)(((((u_expect(((((2LL))))))))));
alir_baris = 4883;
(void)(((((u_expect(((((25LL))))))))));
} else if ((alir_baris = 4884, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (44LL)))))) {
alir_baris = 4885;
(void)(((((u_skip_extern_decl())))));
} else if ((alir_baris = 4886, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (29LL)))))) {
alir_baris = 4887;
(void)(((((u_emit_function())))));
} else if ((alir_baris = 4888, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (30LL)))))) {
alir_baris = 4889;
(void)(((((u_emit_top_state())))));
} else if ((alir_baris = 4890, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (40LL)))))) {
alir_baris = 4891;
(void)(((((u_skip_struct())))));
} else if ((alir_baris = 4892, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (42LL)))))) {
alir_baris = 4893;
(void)(((((u_skip_struct())))));
} else {
alir_baris = 4895;
(void)(((((u_target)))) = ((((1LL)))));
alir_baris = 4896;
(void)(((((u_emit_stmt())))));
}





}
alir_baris = 4899;
return ((((0LL))));
    return 0;
}

int64_t u_copy_pre(void) {
alir_baris = 4903;
int64_t u_k = 0;
alir_baris = 4904;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4905;
while ((alir_baris = 4905, ((((u_k < u_pre_len)))))) {
alir_baris = 4906;
(void)(((((u_oadd(((((u_pre[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_pre)/sizeof(u_pre[0])))]))))))))));
alir_baris = 4907;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4909;
return ((((0LL))));
    return 0;
}

int64_t u_copy_mb(void) {
alir_baris = 4913;
int64_t u_k = 0;
alir_baris = 4914;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4915;
while ((alir_baris = 4915, ((((u_k < u_mb_len)))))) {
alir_baris = 4916;
(void)(((((u_oadd(((((u_mb[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_mb)/sizeof(u_mb[0])))]))))))))));
alir_baris = 4917;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4919;
return ((((0LL))));
    return 0;
}

int64_t u_assemble(void) {
alir_baris = 4923;
int64_t u_i = 0;
alir_baris = 4924;
int64_t u_k = 0;
alir_baris = 4925;
(void)(((((u_out_len)))) = ((((0LL)))));
alir_baris = 4926;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#include <inttypes.h>\n#include <stdint.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n")))))))))));
alir_baris = 4927;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 4928;
while ((alir_baris = 4928, ((((u_i < u_inc_count)))))) {
alir_baris = 4929;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#include <")))))))))));
alir_baris = 4930;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4931;
while ((alir_baris = 4931, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_inc_tok[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))]))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 4932;
(void)(((((u_oadd(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_inc_tok[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))]))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 4933;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4935;
(void)(((((u_oadds(((((((int64_t)(intptr_t)">\n")))))))))));
alir_baris = 4936;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 4938;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"\n")))))))))));
alir_baris = 4939;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static _Thread_local int64_t alir_baris __attribute__((unused)) = 0;\nstatic inline void alir_gagal(void) {\n    if (alir_baris > 0) {\n        fprintf(stderr, \" (baris %lld)\", (long long)alir_baris);\n    }\n    fprintf(stderr, \"\\n\");\n    exit(1);\n}\n\n")))))))))));
alir_baris = 4940;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#define ALIR_META_INIT_CAP 256u\ntypedef struct {\n    uintptr_t key;\n    int64_t size;\n    unsigned char kind;\n} alir_meta_entry;\nstatic alir_meta_entry *alir_meta_slots;\nstatic size_t alir_meta_cap;\nstatic size_t alir_meta_used;\n\nstatic inline size_t alir_meta_hash(uintptr_t key) {\n    uint64_t value = (uint64_t)key;\n    value ^= value >> 33;\n    value *= UINT64_C(0xff51afd7ed558ccd);\n    value ^= value >> 33;\n    value *= UINT64_C(0xc4ceb9fe1a85ec53);\n    value ^= value >> 33;\n    return (size_t)value;\n}\n\nstatic inline size_t alir_meta_find(alir_meta_entry *slots, size_t cap, uintptr_t key) {\n    size_t index = alir_meta_hash(key) & (cap - 1u);\n    while (slots[index].kind != 0 && slots[index].key != key) {\n        index = (index + 1u) & (cap - 1u);\n    }\n    return index;\n}\n\nstatic inline void alir_meta_grow(void) {\n    alir_meta_entry *slots;\n    size_t cap;\n    size_t i;\n    if (alir_meta_cap > SIZE_MAX / 2u) {\n        fprintf(stderr, \"alir: tabel alokasi terlalu besar\");\n        alir_gagal();\n    }\n    cap = alir_meta_cap == 0 ? ALIR_META_INIT_CAP : alir_meta_cap * 2u;\n    slots = (alir_meta_entry *)calloc(cap, sizeof(alir_meta_entry));\n    if (slots == NULL) {\n        fprintf(stderr, \"alir: tabel alokasi gagal tumbuh\");\n        alir_gagal();\n    }\n    for (i = 0; i < alir_meta_cap; i++) {\n        if (alir_meta_slots[i].kind != 0) {\n            size_t target = alir_meta_find(slots, cap, alir_meta_slots[i].key);\n            slots[target] = alir_meta_slots[i];\n        }\n    }\n    free(alir_meta_slots);\n    alir_meta_slots = slots;\n    alir_meta_cap = cap;\n}\n\nstatic inline void alir_meta_set(uintptr_t key, int64_t size, unsigned char kind) {\n    size_t index;\n    if (alir_meta_cap == 0 || alir_meta_used + 1u > (alir_meta_cap / 4u) * 3u) {\n        alir_meta_grow();\n    }\n    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n    if (alir_meta_slots[index].kind == 0) {\n        alir_meta_slots[index].key = key;\n        alir_meta_used += 1u;\n    }\n    alir_meta_slots[index].size = size;\n    alir_meta_slots[index].kind = kind;\n}\n\nstatic inline alir_meta_entry *alir_meta_lookup(uintptr_t key) {\n    size_t index;\n    if (alir_meta_cap == 0) {\n        return NULL;\n    }\n    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n    if (alir_meta_slots[index].kind == 0) {\n        return NULL;\n    }\n    return &alir_meta_slots[index];\n}\n\nstatic inline int64_t alir_idx(int64_t index, int64_t size) {\n    if (index < 0 || index >= size) {\n        fprintf(stderr, \"alir: index out of range\");\n        alir_gagal();\n    }\n    return index;\n}\n\n")))))))))));
alir_baris = 4941;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline __attribute__((always_inline)) const char *alir_teks_check_len(const char *text, const char *who, size_t *length) {\n    alir_meta_entry *entry;\n    if (text == NULL) {\n        fprintf(stderr, \"alir: %s on null text\", who);\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry != NULL) {\n        if (entry->kind == 4) {\n            fprintf(stderr, \"alir: %s on freed text\", who);\n            alir_gagal();\n        }\n        if (entry->kind != 3) {\n            fprintf(stderr, \"alir: %s on invalid text\", who);\n            alir_gagal();\n        }\n        *length = (size_t)entry->size;\n    } else {\n        *length = strlen(text);\n    }\n    return text;\n}\n\nstatic inline const char *alir_teks_check(const char *text, const char *who) {\n    alir_meta_entry *entry;\n    if (text == NULL) {\n        fprintf(stderr, \"alir: %s on null text\", who);\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry != NULL) {\n        if (entry->kind == 4) {\n            fprintf(stderr, \"alir: %s on freed text\", who);\n            alir_gagal();\n        }\n        if (entry->kind != 3) {\n            fprintf(stderr, \"alir: %s on invalid text\", who);\n            alir_gagal();\n        }\n    }\n    return text;\n}\n\nstatic inline int64_t alir_teks_panjang(const char *text) {\n    size_t length;\n    (void)alir_teks_check_len(text, \"panjang\", &length);\n    return (int64_t)length;\n}\n\n")))))))))));
alir_baris = 4942;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_byte_teks(const char *text, int64_t index) {\n    size_t length;\n    text = alir_teks_check_len(text, \"byte_teks\", &length);\n    if (index < 0 || (uint64_t)index >= (uint64_t)length) {\n        fprintf(stderr, \"alir: byte_teks out of range\");\n        alir_gagal();\n    }\n    return (int64_t)(unsigned char)text[index];\n}\n\n")))))))))));
alir_baris = 4943;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_teks_eq(const char *a, const char *b) {\n    size_t la;\n    size_t lb;\n    a = alir_teks_check_len(a, \"teks_eq\", &la);\n    b = alir_teks_check_len(b, \"teks_eq\", &lb);\n    if (la != lb) {\n        return 0;\n    }\n    return (la == 0 || memcmp(a, b, la) == 0) ? 1 : 0;\n}\n\n")))))))))));
alir_baris = 4944;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_alokasi_teks(int64_t n) {\n    char *memory;\n    if (n < 0) {\n        fprintf(stderr, \"alir: alokasi_teks ukuran negatif\");\n        alir_gagal();\n    }\n    if ((uint64_t)n > (uint64_t)SIZE_MAX - 1u) {\n        fprintf(stderr, \"alir: alokasi_teks gagal\");\n        alir_gagal();\n    }\n    memory = (char *)malloc((size_t)n + 1u);\n    if (memory == NULL) {\n        fprintf(stderr, \"alir: alokasi_teks gagal\");\n        alir_gagal();\n    }\n    memset(memory, 0, (size_t)n + 1u);\n    alir_meta_set((uintptr_t)memory, 0, 3);\n    return (int64_t)(intptr_t)memory;\n}\n\nstatic inline const char *alir_teks_salin(const char *text) {\n    size_t length;\n    char *copy;\n    text = alir_teks_check_len(text, \"teks_salin\", &length);\n    copy = (char *)malloc(length + 1u);\n    if (copy == NULL) {\n        fprintf(stderr, \"alir: teks_salin gagal\");\n        alir_gagal();\n    }\n    memcpy(copy, text, length + 1u);\n    alir_meta_set((uintptr_t)copy, (int64_t)length, 3);\n    return copy;\n}\n\nstatic inline const char *alir_teks_gabung(const char *a, const char *b) {\n    size_t la;\n    size_t lb;\n    char *joined;\n    a = alir_teks_check_len(a, \"teks_gabung\", &la);\n    b = alir_teks_check_len(b, \"teks_gabung\", &lb);\n    if (la > SIZE_MAX - lb - 1u) {\n        fprintf(stderr, \"alir: teks_gabung gagal\");\n        alir_gagal();\n    }\n    joined = (char *)malloc(la + lb + 1u);\n    if (joined == NULL) {\n        fprintf(stderr, \"alir: teks_gabung gagal\");\n        alir_gagal();\n    }\n    memcpy(joined, a, la);\n    memcpy(joined + la, b, lb + 1u);\n    alir_meta_set((uintptr_t)joined, (int64_t)(la + lb), 3);\n    return joined;\n}\n\nstatic inline int64_t alir_bebas_teks(int64_t *slot) {\n    const char *text;\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == 0) {\n        fprintf(stderr, \"alir: bebas_teks on null text\");\n        alir_gagal();\n    }\n    text = (const char *)(intptr_t)(*slot);\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry == NULL) {\n        fprintf(stderr, \"alir: bebas_teks on non-heap text\");\n        alir_gagal();\n    }\n    if (entry->kind == 4) {\n        fprintf(stderr, \"alir: bebas_teks on freed text\");\n        alir_gagal();\n    }\n    if (entry->kind != 3) {\n        fprintf(stderr, \"alir: bebas_teks on invalid text\");\n        alir_gagal();\n    }\n    free((void *)text);\n    entry->kind = 4;\n    entry->size = 0;\n    *slot = 0;\n    return 0;\n}\n\n")))))))))));
alir_baris = 4945;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline void *alir_alok(int64_t n) {\n    void *p;\n    if (n < 0 || (uint64_t)n > (uint64_t)SIZE_MAX) {\n        fprintf(stderr, \"alir: alok ukuran tidak valid\");\n        alir_gagal();\n    }\n    p = calloc(1u, n == 0 ? 1u : (size_t)n);\n    if (p == NULL) {\n        fprintf(stderr, \"alir: alok gagal\");\n        alir_gagal();\n    }\n    alir_meta_set((uintptr_t)p, n, 1);\n    return p;\n}\n\nstatic inline int64_t alir_bebas(void **slot) {\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == NULL) {\n        fprintf(stderr, \"alir: bebas pada pointer kosong\");\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)(*slot));\n    if (entry == NULL) {\n        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\");\n        alir_gagal();\n    }\n    if (entry->kind == 2) {\n        fprintf(stderr, \"alir: bebas pada pointer yang sudah dibebaskan\");\n        alir_gagal();\n    }\n    if (entry->kind != 1) {\n        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\");\n        alir_gagal();\n    }\n    free(*slot);\n    entry->kind = 2;\n    entry->size = 0;\n    *slot = NULL;\n    return 0;\n}\n\nstatic __attribute__((noinline, unused)) int64_t alir_ptr_set(void *p, int64_t off, int64_t value) {\n    alir_meta_entry *entry;\n    if (p == NULL || off < 0 || value < 0 || value > 255) {\n        fprintf(stderr, \"alir: ptr_set di luar batas\");\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)p);\n    if (entry == NULL || entry->kind != 1) {\n        if (entry != NULL && entry->kind == 2) {\n            fprintf(stderr, \"alir: ptr_set pada pointer yang sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: ptr_set pada pointer tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    if (off >= entry->size) {\n        fprintf(stderr, \"alir: ptr_set di luar batas\");\n        alir_gagal();\n    }\n    ((unsigned char *)p)[off] = (unsigned char)value;\n    return value;\n}\n\nstatic __attribute__((noinline, unused)) int64_t alir_ptr_byte(void *p, int64_t off) {\n    alir_meta_entry *entry;\n    if (p == NULL || off < 0) {\n        fprintf(stderr, \"alir: ptr_byte di luar batas\");\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)p);\n    if (entry == NULL || entry->kind != 1) {\n        if (entry != NULL && entry->kind == 2) {\n            fprintf(stderr, \"alir: ptr_byte pada pointer yang sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: ptr_byte pada pointer tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    if (off >= entry->size) {\n        fprintf(stderr, \"alir: ptr_byte di luar batas\");\n        alir_gagal();\n    }\n    return (int64_t)((unsigned char *)p)[off];\n}\n\n")))))))))));
alir_baris = 4946;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"typedef struct { int64_t *data; int64_t len; int64_t cap; } alir_daftar;\nstatic inline void *alir_daftar_baru(void) {\n    alir_daftar *d = (alir_daftar *)calloc(1u, sizeof(alir_daftar));\n    if (d == NULL) { fprintf(stderr, \"alir: daftar_baru gagal\"); alir_gagal(); }\n    alir_meta_set((uintptr_t)d, 0, 5);\n    return (void *)d;\n}\nstatic inline alir_daftar *alir_daftar_check(void *h) {\n    alir_meta_entry *entry;\n    if (h == NULL) { fprintf(stderr, \"alir: daftar kosong\"); alir_gagal(); }\n    entry = alir_meta_lookup((uintptr_t)h);\n    if (entry == NULL || entry->kind != 5) {\n        if (entry != NULL && entry->kind == 6) {\n            fprintf(stderr, \"alir: daftar sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: daftar tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    return (alir_daftar *)h;\n}\nstatic inline int64_t alir_daftar_dorong(void *h, int64_t v) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (d->len == d->cap) {\n        int64_t nc = d->cap == 0 ? 4 : d->cap * 2;\n        int64_t *nd;\n        if (nc < d->cap || (uint64_t)nc > SIZE_MAX / sizeof(int64_t)) { fprintf(stderr, \"alir: daftar terlalu besar\"); alir_gagal(); }\n        nd = (int64_t *)realloc(d->data, (size_t)nc * sizeof(int64_t));\n        if (nd == NULL) { fprintf(stderr, \"alir: daftar gagal tumbuh\"); alir_gagal(); }\n        d->data = nd; d->cap = nc;\n    }\n    d->data[d->len++] = v; return v;\n}\nstatic inline int64_t alir_daftar_panjang(void *h) {\n    alir_daftar *d = alir_daftar_check(h);\n    return d->len;\n}\nstatic inline int64_t alir_daftar_ambil(void *h, int64_t i) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\"); alir_gagal(); }\n    return d->data[i];\n}\nstatic inline int64_t alir_daftar_ubah(void *h, int64_t i, int64_t v) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\"); alir_gagal(); }\n    d->data[i] = v; return v;\n}\nstatic inline int64_t alir_daftar_bebas(void **slot) {\n    alir_daftar *d;\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == NULL) { fprintf(stderr, \"alir: daftar_bebas pada daftar kosong\"); alir_gagal(); }\n    entry = alir_meta_lookup((uintptr_t)(*slot));\n    if (entry == NULL || entry->kind != 5) {\n        if (entry != NULL && entry->kind == 6) {\n            fprintf(stderr, \"alir: daftar_bebas pada daftar yang sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: daftar_bebas pada daftar tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    d = (alir_daftar *)(*slot); free(d->data); free(d); entry->kind = 6; entry->size = 0; *slot = NULL; return 0;\n}\n\n")))))))))));
alir_baris = 4947;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline const char *alir_teks_dari_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t array_size) {\n    char *memory;\n    int64_t i;\n    if (buffer == NULL || start < 0 || length < 0 || start > array_size || length > array_size - start) {\n        fprintf(stderr, \"alir: teks_dari_arr di luar batas\");\n        alir_gagal();\n    }\n    if ((uint64_t)length > (uint64_t)SIZE_MAX - 1u) {\n        fprintf(stderr, \"alir: teks_dari_arr gagal\");\n        alir_gagal();\n    }\n    memory = (char *)malloc((size_t)length + 1u);\n    if (memory == NULL) {\n        fprintf(stderr, \"alir: teks_dari_arr gagal\");\n        alir_gagal();\n    }\n    for (i = 0; i < length; i++) {\n        int64_t value = buffer[start + i];\n        if (value < 0 || value > 255) {\n            fprintf(stderr, \"alir: teks_dari_arr bukan byte\");\n            alir_gagal();\n        }\n        memory[i] = (char)value;\n    }\n    memory[length] = '\\0';\n    alir_meta_set((uintptr_t)memory, length, 3);\n    return memory;\n}\n\n")))))))))));
alir_baris = 4948;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_tulis_byte(int64_t value) {\n    if (value < 0 || value > 255) {\n        fprintf(stderr, \"alir: tulis_byte out of range\");\n        alir_gagal();\n    }\n    return (int64_t)fputc((int)value, stdout);\n}\n\nstatic inline int64_t alir_keluar(int64_t code) {\n    if (code < 0 || code > 255) {\n        fprintf(stderr, \"alir: keluar out of range\");\n        alir_gagal();\n    }\n    exit((int)code);\n}\n\n")))))))))));
alir_baris = 4949;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_addsub(int64_t a, int64_t op, int64_t b) {\n    int64_t result;\n    if (op == 0) {\n        if (__builtin_add_overflow(a, b, &result)) {\n            fprintf(stderr, \"alir: integer overflow\");\n            alir_gagal();\n        }\n        return result;\n    }\n    if (__builtin_sub_overflow(a, b, &result)) {\n        fprintf(stderr, \"alir: integer overflow\");\n        alir_gagal();\n    }\n    return result;\n}\n\n")))))))))));
alir_baris = 4950;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_muldivmod(int64_t a, int64_t op, int64_t b) {\n    int64_t result;\n    if (op == 0) {\n        if (__builtin_mul_overflow(a, b, &result)) {\n            fprintf(stderr, \"alir: integer overflow\");\n            alir_gagal();\n        }\n        return result;\n    }\n    if (b == 0) {\n        if (op == 1) {\n            fprintf(stderr, \"alir: division by zero\");\n        } else {\n            fprintf(stderr, \"alir: modulo by zero\");\n        }\n        alir_gagal();\n    }\n    if (a == INT64_MIN && b == -1) {\n        fprintf(stderr, \"alir: integer overflow\");\n        alir_gagal();\n    }\n    if (op == 1) {\n        return a / b;\n    }\n    return a % b;\n}\n\n")))))))))));
alir_baris = 4951;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_neg(int64_t value) {\n    if (value == INT64_MIN) {\n        fprintf(stderr, \"alir: integer overflow\");\n        alir_gagal();\n    }\n    return -value;\n}\n\n")))))))))));
alir_baris = 4952;
if ((alir_baris = 4952, ((((u_uses_arg) == (1LL)))))) {
alir_baris = 4953;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int alir_argc;\nstatic char **alir_argv;\n\n")))))))))));
alir_baris = 4954;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int64_t alir_arg(int64_t index) {\n    if (index < 0 || index >= (int64_t)alir_argc) {\n        return (int64_t)(intptr_t)\"\";\n    }\n    return (int64_t)(intptr_t)alir_argv[index];\n}\n\n")))))))))));
}
alir_baris = 4956;
if ((alir_baris = 4956, ((((u_uses_baca) == (1LL)))))) {
alir_baris = 4957;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int64_t alir_baca_file(int64_t path, int64_t *buffer, int64_t capacity, int64_t array_size) {\n    FILE *file;\n    const char *path_text;\n    size_t path_len;\n    unsigned char chunk[4096];\n    int64_t count = 0;\n    size_t got;\n    size_t k;\n    if ((const char *)(intptr_t)path == NULL || buffer == NULL || capacity < 0 || capacity > array_size) {\n        return -1;\n    }\n    path_text = alir_teks_check_len((const char *)(intptr_t)path, \"baca_file\", &path_len);\n    if (strlen(path_text) != path_len) {\n        return -1;\n    }\n    file = fopen(path_text, \"rb\");\n    if (file == NULL) {\n        return -1;\n    }\n    while ((got = fread(chunk, 1u, sizeof(chunk), file)) > 0) {\n        if ((uint64_t)got > (uint64_t)(capacity - count)) {\n            fclose(file);\n            return -1;\n        }\n        for (k = 0; k < got; k++) {\n            buffer[count] = (int64_t)chunk[k];\n            count++;\n        }\n    }\n    if (ferror(file)) {\n        fclose(file);\n        return -1;\n    }\n    fclose(file);\n    return count;\n}\n\n")))))))))));
}
alir_baris = 4959;
if ((alir_baris = 4959, ((((u_uses_tulis) == (1LL)))))) {
alir_baris = 4960;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static void alir_tulis_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t capacity) {\n    unsigned char chunk[4096];\n    int64_t i;\n    int64_t n;\n    int64_t k;\n    if (buffer == NULL || start < 0 || length < 0 || start > capacity || length > capacity - start) {\n        fprintf(stderr, \"alir: tulis_arr out of range\");\n        alir_gagal();\n    }\n    i = 0;\n    while (i < length) {\n        n = length - i;\n        if (n > 4096) {\n            n = 4096;\n        }\n        for (k = 0; k < n; k++) {\n            chunk[k] = (unsigned char)buffer[start + i + k];\n        }\n        (void)fwrite(chunk, 1u, (size_t)n, stdout);\n        i = i + n;\n    }\n}\n\n")))))))))));
}
alir_baris = 4962;
(void)(((((u_copy_pre())))));
alir_baris = 4963;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"int main(int argc, char **argv) {\n    (void)argc;\n    (void)argv;\n")))))))))));
alir_baris = 4964;
if ((alir_baris = 4964, ((((u_uses_arg) == (1LL)))))) {
alir_baris = 4965;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"    alir_argc = argc;\n    alir_argv = argv;\n")))))))))));
}
alir_baris = 4967;
(void)(((((u_copy_mb())))));
alir_baris = 4968;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"    return 0;\n}\n")))))))))));
alir_baris = 4969;
return ((((0LL))));
    return 0;
}

int64_t u_imp_fail(int64_t u_message, int64_t u_ln) {
    (void)u_message;
    (void)u_ln;
alir_baris = 4973;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: line ")))))), "tulis_galat"), stderr))))));
alir_baris = 4974;
(void)(((((fprintf(stderr, "%lld", (long long)(((((u_ln)))))))))));
alir_baris = 4975;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)": ")))))), "tulis_galat"), stderr))))));
alir_baris = 4976;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((u_message))))), "tulis_galat"), stderr))))));
alir_baris = 4977;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"\n")))))), "tulis_galat"), stderr))))));
alir_baris = 4978;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
alir_baris = 4979;
return ((((0LL))));
    return 0;
}

int64_t u_imp_read(int64_t u_d, int64_t u_path) {
    (void)u_d;
    (void)u_path;
alir_baris = 4983;
if ((alir_baris = 4983, ((((u_d) == (0LL)))))) {
alir_baris = 4984;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s0)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s0)/sizeof(u_imp_s0[0])))))));
}
alir_baris = 4986;
if ((alir_baris = 4986, ((((u_d) == (1LL)))))) {
alir_baris = 4987;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s1)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s1)/sizeof(u_imp_s1[0])))))));
}
alir_baris = 4989;
if ((alir_baris = 4989, ((((u_d) == (2LL)))))) {
alir_baris = 4990;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s2)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s2)/sizeof(u_imp_s2[0])))))));
}
alir_baris = 4992;
if ((alir_baris = 4992, ((((u_d) == (3LL)))))) {
alir_baris = 4993;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s3)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s3)/sizeof(u_imp_s3[0])))))));
}
alir_baris = 4995;
if ((alir_baris = 4995, ((((u_d) == (4LL)))))) {
alir_baris = 4996;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s4)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s4)/sizeof(u_imp_s4[0])))))));
}
alir_baris = 4998;
if ((alir_baris = 4998, ((((u_d) == (5LL)))))) {
alir_baris = 4999;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s5)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s5)/sizeof(u_imp_s5[0])))))));
}
alir_baris = 5001;
if ((alir_baris = 5001, ((((u_d) == (6LL)))))) {
alir_baris = 5002;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s6)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s6)/sizeof(u_imp_s6[0])))))));
}
alir_baris = 5004;
if ((alir_baris = 5004, ((((u_d) == (7LL)))))) {
alir_baris = 5005;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s7)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s7)/sizeof(u_imp_s7[0])))))));
}
alir_baris = 5007;
return ((((alir_neg(1LL)))));
    return 0;
}

int64_t u_imp_at(int64_t u_d, int64_t u_idx) {
    (void)u_d;
    (void)u_idx;
alir_baris = 5011;
if ((alir_baris = 5011, ((((u_d) == (0LL)))))) {
alir_baris = 5012;
return ((((u_imp_s0[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s0)/sizeof(u_imp_s0[0])))]))));
}
alir_baris = 5014;
if ((alir_baris = 5014, ((((u_d) == (1LL)))))) {
alir_baris = 5015;
return ((((u_imp_s1[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s1)/sizeof(u_imp_s1[0])))]))));
}
alir_baris = 5017;
if ((alir_baris = 5017, ((((u_d) == (2LL)))))) {
alir_baris = 5018;
return ((((u_imp_s2[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s2)/sizeof(u_imp_s2[0])))]))));
}
alir_baris = 5020;
if ((alir_baris = 5020, ((((u_d) == (3LL)))))) {
alir_baris = 5021;
return ((((u_imp_s3[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s3)/sizeof(u_imp_s3[0])))]))));
}
alir_baris = 5023;
if ((alir_baris = 5023, ((((u_d) == (4LL)))))) {
alir_baris = 5024;
return ((((u_imp_s4[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s4)/sizeof(u_imp_s4[0])))]))));
}
alir_baris = 5026;
if ((alir_baris = 5026, ((((u_d) == (5LL)))))) {
alir_baris = 5027;
return ((((u_imp_s5[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s5)/sizeof(u_imp_s5[0])))]))));
}
alir_baris = 5029;
if ((alir_baris = 5029, ((((u_d) == (6LL)))))) {
alir_baris = 5030;
return ((((u_imp_s6[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s6)/sizeof(u_imp_s6[0])))]))));
}
alir_baris = 5032;
return ((((u_imp_s7[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s7)/sizeof(u_imp_s7[0])))]))));
    return 0;
}

int64_t u_imp_remember(int64_t u_path) {
    (void)u_path;
alir_baris = 5036;
int64_t u_off = 0;
alir_baris = 5037;
int64_t u_n = 0;
alir_baris = 5038;
int64_t u_i = 0;
alir_baris = 5039;
(void)(((((u_off)))) = ((((u_imp_pb_len)))));
alir_baris = 5040;
(void)(((((u_n)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
alir_baris = 5041;
if ((alir_baris = 5041, ((((alir_addsub(u_imp_pb_len, (int64_t)0, u_n) > 131072LL)))))) {
alir_baris = 5042;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: path terlalu panjang"))))), ((((0LL))))))))));
}
alir_baris = 5044;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5045;
while ((alir_baris = 5045, ((((u_i < u_n)))))) {
alir_baris = 5046;
(void)(((((u_imp_pb[alir_idx((int64_t)(((((u_imp_pb_len))))), (int64_t)(sizeof(u_imp_pb)/sizeof(u_imp_pb[0])))])))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))))));
alir_baris = 5047;
(void)(((((u_imp_pb_len)))) = ((((alir_addsub(u_imp_pb_len, (int64_t)0, 1LL))))));
alir_baris = 5048;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5050;
return ((((u_off))));
    return 0;
}

int64_t u_imp_same(int64_t u_off, int64_t u_len, int64_t u_path) {
    (void)u_off;
    (void)u_len;
    (void)u_path;
alir_baris = 5054;
int64_t u_i = 0;
alir_baris = 5055;
int64_t u_n = 0;
alir_baris = 5056;
(void)(((((u_n)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
alir_baris = 5057;
if ((alir_baris = 5057, ((((u_n) != (u_len)))))) {
alir_baris = 5058;
return ((((0LL))));
}
alir_baris = 5060;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5061;
while ((alir_baris = 5061, ((((u_i < u_n)))))) {
alir_baris = 5062;
if ((alir_baris = 5062, ((({ int64_t alir_e137_0 = (int64_t)(intptr_t)((u_imp_pb[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_imp_pb)/sizeof(u_imp_pb[0])))])); int64_t alir_e137_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))); int64_t alir_e137_r = (alir_e137_0  != alir_e137_1); alir_e137_r; }))))) {
alir_baris = 5063;
return ((((0LL))));
}
alir_baris = 5065;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5067;
return ((((1LL))));
    return 0;
}

int64_t u_imp_push_ex(int64_t u_c, int64_t u_ln) {
    (void)u_c;
    (void)u_ln;
alir_baris = 5071;
if ((alir_baris = 5071, ((((u_ex_len >= 1048576LL)))))) {
alir_baris = 5072;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: hasil ekspansi terlalu besar"))))), ((((u_ln))))))))));
}
alir_baris = 5074;
(void)(((((u_ex[alir_idx((int64_t)(((((u_ex_len))))), (int64_t)(sizeof(u_ex)/sizeof(u_ex[0])))])))) = ((((u_c)))));
alir_baris = 5075;
(void)(((((u_ex_len)))) = ((((alir_addsub(u_ex_len, (int64_t)0, 1LL))))));
alir_baris = 5076;
return ((((0LL))));
    return 0;
}

int64_t u_imp_expand(int64_t u_path, int64_t u_depth, int64_t u_from_line) {
    (void)u_path;
    (void)u_depth;
    (void)u_from_line;
alir_baris = 5080;
int64_t u_n = 0;
alir_baris = 5081;
int64_t u_plen = 0;
alir_baris = 5082;
int64_t u_i = 0;
alir_baris = 5083;
int64_t u_k = 0;
alir_baris = 5084;
int64_t u_c = 0;
alir_baris = 5085;
int64_t u_rc = 0;
alir_baris = 5086;
int64_t u_line = 0;
alir_baris = 5087;
int64_t u_seen = 0;
alir_baris = 5088;
int64_t u_start = 0;
alir_baris = 5089;
int64_t u_wlen = 0;
alir_baris = 5090;
int64_t u_slash = 0;
alir_baris = 5091;
int64_t u_dlen = 0;
alir_baris = 5092;
int64_t u_rlen = 0;
alir_baris = 5093;
int64_t u_q = 0;
alir_baris = 5094;
int64_t u_is_word = 0;
alir_baris = 5095;
int64_t u_child = 0;
alir_baris = 5096;
int64_t u_dirteks = 0;
alir_baris = 5097;
int64_t u_relteks = 0;
alir_baris = 5099;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5100;
while ((alir_baris = 5100, ((((u_i < u_imp_depth)))))) {
alir_baris = 5101;
if ((alir_baris = 5101, ((({ int64_t alir_e138_0 = (int64_t)(intptr_t)((u_imp_same(((((u_imp_st_off[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))])))), ((((u_imp_st_len[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))])))), ((((u_path))))))); int64_t alir_e138_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e138_r = (alir_e138_0  == alir_e138_1); alir_e138_r; }))))) {
alir_baris = 5102;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor siklus"))))), ((((u_from_line))))))))));
}
alir_baris = 5104;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5106;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5107;
while ((alir_baris = 5107, ((((u_i < u_imp_hv_count)))))) {
alir_baris = 5108;
if ((alir_baris = 5108, ((({ int64_t alir_e139_0 = (int64_t)(intptr_t)((u_imp_same(((((u_imp_hv_off[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_hv_off)/sizeof(u_imp_hv_off[0])))])))), ((((u_imp_hv_len[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_hv_len)/sizeof(u_imp_hv_len[0])))])))), ((((u_path))))))); int64_t alir_e139_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e139_r = (alir_e139_0  == alir_e139_1); alir_e139_r; }))))) {
alir_baris = 5109;
return ((((0LL))));
}
alir_baris = 5111;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5113;
if ((alir_baris = 5113, ((((u_depth >= 8LL)))))) {
alir_baris = 5114;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor terlalu dalam"))))), ((((u_from_line))))))))));
}
alir_baris = 5116;
(void)(((((u_plen)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
alir_baris = 5117;
(void)(((((u_imp_st_off[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))])))) = ((((u_imp_remember(((((u_path))))))))));
alir_baris = 5118;
(void)(((((u_imp_st_len[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))])))) = ((((u_plen)))));
alir_baris = 5119;
(void)(((((u_imp_depth)))) = ((((alir_addsub(u_imp_depth, (int64_t)0, 1LL))))));
alir_baris = 5120;
(void)(((((u_n)))) = ((((u_imp_read(((((u_depth)))), ((((u_path))))))))));
alir_baris = 5121;
if ((alir_baris = 5121, ((((u_n < 0LL)))))) {
alir_baris = 5122;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor tidak bisa membaca file"))))), ((((u_from_line))))))))));
}
alir_baris = 5125;
(void)(((((u_slash)))) = ((((alir_neg(1LL))))));
alir_baris = 5126;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5127;
while ((alir_baris = 5127, ((((u_i < u_plen)))))) {
alir_baris = 5128;
if ((alir_baris = 5128, ((({ int64_t alir_e140_0 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))); int64_t alir_e140_1 = (int64_t)(intptr_t)((47LL)); int64_t alir_e140_r = (alir_e140_0  == alir_e140_1); alir_e140_r; }))))) {
alir_baris = 5129;
(void)(((((u_slash)))) = ((((u_i)))));
}
alir_baris = 5131;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5133;
(void)(((((u_dlen)))) = ((((alir_addsub(u_slash, (int64_t)0, 1LL))))));
alir_baris = 5134;
if ((alir_baris = 5134, ((((u_dlen > 4096LL)))))) {
alir_baris = 5135;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: path terlalu panjang"))))), ((((u_from_line))))))))));
}
alir_baris = 5137;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5138;
while ((alir_baris = 5138, ((((u_i < u_dlen)))))) {
alir_baris = 5139;
(void)(((((u_imp_tmp[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0])))])))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))))));
alir_baris = 5140;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5142;
(void)(((((u_dirteks)))) = (((((int64_t)(intptr_t)alir_teks_dari_arr(((((u_imp_tmp)))), ((((0LL)))), ((((u_dlen)))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0]))))))));
alir_baris = 5144;
(void)(((((u_line)))) = ((((1LL)))));
alir_baris = 5145;
(void)(((((u_seen)))) = ((((0LL)))));
alir_baris = 5146;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5147;
while ((alir_baris = 5147, ((((u_i < u_n)))))) {
alir_baris = 5148;
(void)(((((u_c)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5149;
if ((alir_baris = 5149, ((((u_c) == (10LL)))))) {
alir_baris = 5150;
(void)(((((u_imp_push_ex(((((10LL)))), ((((u_line))))))))));
alir_baris = 5151;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5152;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5153, ((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (13LL)))))) {
alir_baris = 5154;
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
alir_baris = 5155;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5156, ((((u_c) == (35LL)))))) {
alir_baris = 5157;
while ((alir_baris = 5157, ((((u_i < u_n)) && ({ int64_t alir_e141_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e141_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e141_r = (alir_e141_0  != alir_e141_1); alir_e141_r; }))))) {
alir_baris = 5158;
(void)(((((({ int64_t alir_q142_0 = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))); int64_t alir_q142_1 = ((((u_line)))); u_imp_push_ex(alir_q142_0, alir_q142_1); }))))));
alir_baris = 5159;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 5161, ((((u_c) == (34LL)))))) {
alir_baris = 5162;
(void)(((((u_seen)))) = ((((1LL)))));
alir_baris = 5163;
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
alir_baris = 5164;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5165;
(void)(((((u_q)))) = ((((0LL)))));
alir_baris = 5166;
while ((alir_baris = 5166, ((((u_i < u_n)) && ((u_q) == (0LL)))))) {
alir_baris = 5167;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5168;
(void)(((((u_imp_push_ex(((((u_rc)))), ((((u_line))))))))));
alir_baris = 5169;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5170;
if ((alir_baris = 5170, ((((u_rc) == (92LL)) && ((u_i < u_n)))))) {
alir_baris = 5171;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5172;
if ((alir_baris = 5172, ((((u_rc) == (10LL)))))) {
alir_baris = 5173;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}
alir_baris = 5175;
(void)(((((u_imp_push_ex(((((u_rc)))), ((((u_line))))))))));
alir_baris = 5176;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5177, ((((u_rc) == (34LL)))))) {
alir_baris = 5178;
(void)(((((u_q)))) = ((((1LL)))));
} else if ((alir_baris = 5179, ((((u_rc) == (10LL)))))) {
alir_baris = 5180;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}


}
} else if ((alir_baris = 5183, ((((u_is_letter(((((u_c)))))))) || (((u_is_digit(((((u_c))))))))))) {
alir_baris = 5184;
(void)(((((u_start)))) = ((((u_i)))));
alir_baris = 5185;
while ((alir_baris = 5185, ((((u_i < u_n)) && (((((((u_is_letter(((((u_imp_at(((((u_depth)))), ((((u_i))))))))))))) || (((u_is_digit(((((u_imp_at(((((u_depth)))), ((((u_i))))))))))))))))))))) {
alir_baris = 5186;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5188;
(void)(((((u_wlen)))) = ((((alir_addsub(u_i, (int64_t)1, u_start))))));
alir_baris = 5189;
(void)(((((u_is_word)))) = ((((0LL)))));
alir_baris = 5190;
if ((alir_baris = 5190, ((((u_wlen) == (5LL)) && ({ int64_t alir_e143_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_start))))))); int64_t alir_e143_1 = (int64_t)(intptr_t)((105LL)); int64_t alir_e143_r = (alir_e143_0  == alir_e143_1); alir_e143_r; }) && ({ int64_t alir_e144_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 1LL)))))))); int64_t alir_e144_1 = (int64_t)(intptr_t)((109LL)); int64_t alir_e144_r = (alir_e144_0  == alir_e144_1); alir_e144_r; }) && ({ int64_t alir_e145_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 2LL)))))))); int64_t alir_e145_1 = (int64_t)(intptr_t)((112LL)); int64_t alir_e145_r = (alir_e145_0  == alir_e145_1); alir_e145_r; }) && ({ int64_t alir_e146_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 3LL)))))))); int64_t alir_e146_1 = (int64_t)(intptr_t)((111LL)); int64_t alir_e146_r = (alir_e146_0  == alir_e146_1); alir_e146_r; }) && ({ int64_t alir_e147_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 4LL)))))))); int64_t alir_e147_1 = (int64_t)(intptr_t)((114LL)); int64_t alir_e147_r = (alir_e147_0  == alir_e147_1); alir_e147_r; }))))) {
alir_baris = 5191;
(void)(((((u_is_word)))) = ((((1LL)))));
}
alir_baris = 5193;
if ((alir_baris = 5193, ((((u_is_word) == (1LL)))))) {
alir_baris = 5194;
if ((alir_baris = 5194, ((((u_seen) == (1LL)))))) {
alir_baris = 5195;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor harus sebelum deklarasi"))))), ((((u_line))))))))));
}
alir_baris = 5197;
(void)(((((u_q)))) = ((((0LL)))));
alir_baris = 5198;
while ((alir_baris = 5198, ((((u_q) == (0LL)))))) {
alir_baris = 5199;
if ((alir_baris = 5199, ((((u_i < u_n)) && (((((({ int64_t alir_e148_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e148_1 = (int64_t)(intptr_t)((32LL)); int64_t alir_e148_r = (alir_e148_0  == alir_e148_1); alir_e148_r; })) || (({ int64_t alir_e149_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e149_1 = (int64_t)(intptr_t)((9LL)); int64_t alir_e149_r = (alir_e149_0  == alir_e149_1); alir_e149_r; })) || (({ int64_t alir_e150_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e150_1 = (int64_t)(intptr_t)((13LL)); int64_t alir_e150_r = (alir_e150_0  == alir_e150_1); alir_e150_r; })))))))))) {
alir_baris = 5200;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5201, ((((u_i < u_n)) && ({ int64_t alir_e151_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e151_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e151_r = (alir_e151_0  == alir_e151_1); alir_e151_r; }))))) {
alir_baris = 5202;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5203;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5204, ((((u_i < u_n)) && ({ int64_t alir_e152_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e152_1 = (int64_t)(intptr_t)((35LL)); int64_t alir_e152_r = (alir_e152_0  == alir_e152_1); alir_e152_r; }))))) {
alir_baris = 5205;
while ((alir_baris = 5205, ((((u_i < u_n)) && ({ int64_t alir_e153_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e153_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e153_r = (alir_e153_0  != alir_e153_1); alir_e153_r; }))))) {
alir_baris = 5206;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else {
alir_baris = 5209;
(void)(((((u_q)))) = ((((1LL)))));
}


}
alir_baris = 5212;
if ((alir_baris = 5212, ((((u_i >= u_n))) || (({ int64_t alir_e154_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e154_1 = (int64_t)(intptr_t)((34LL)); int64_t alir_e154_r = (alir_e154_0  != alir_e154_1); alir_e154_r; }))))) {
alir_baris = 5213;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor butuh path string"))))), ((((u_line))))))))));
}
alir_baris = 5215;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5216;
(void)(((((u_rlen)))) = ((((0LL)))));
alir_baris = 5217;
while ((alir_baris = 5217, ((((u_i < u_n)) && ({ int64_t alir_e155_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e155_1 = (int64_t)(intptr_t)((34LL)); int64_t alir_e155_r = (alir_e155_0  != alir_e155_1); alir_e155_r; }))))) {
alir_baris = 5218;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5219;
if ((alir_baris = 5219, ((((u_rc) == (10LL)))))) {
alir_baris = 5220;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor tidak ditutup"))))), ((((u_line))))))))));
}
alir_baris = 5222;
if ((alir_baris = 5222, ((((u_rc) == (92LL)) && ((alir_addsub(u_i, (int64_t)0, 1LL) < u_n)))))) {
alir_baris = 5223;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5224;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
}
alir_baris = 5226;
if ((alir_baris = 5226, ((((u_rlen >= 4096LL)))))) {
alir_baris = 5227;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor terlalu panjang"))))), ((((u_line))))))))));
}
alir_baris = 5229;
(void)(((((u_imp_tmp[alir_idx((int64_t)(((((u_rlen))))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0])))])))) = ((((u_rc)))));
alir_baris = 5230;
(void)(((((u_rlen)))) = ((((alir_addsub(u_rlen, (int64_t)0, 1LL))))));
alir_baris = 5231;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5233;
if ((alir_baris = 5233, ((((u_i >= u_n)))))) {
alir_baris = 5234;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor tidak ditutup"))))), ((((u_line))))))))));
}
alir_baris = 5236;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5237;
if ((alir_baris = 5237, ((((u_rlen) == (0LL)))))) {
alir_baris = 5238;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor kosong"))))), ((((u_line))))))))));
}
alir_baris = 5240;
(void)(((((u_q)))) = ((((0LL)))));
alir_baris = 5241;
while ((alir_baris = 5241, ((((u_q) == (0LL)))))) {
alir_baris = 5242;
if ((alir_baris = 5242, ((((u_i < u_n)) && (((((({ int64_t alir_e156_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e156_1 = (int64_t)(intptr_t)((32LL)); int64_t alir_e156_r = (alir_e156_0  == alir_e156_1); alir_e156_r; })) || (({ int64_t alir_e157_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e157_1 = (int64_t)(intptr_t)((9LL)); int64_t alir_e157_r = (alir_e157_0  == alir_e157_1); alir_e157_r; })) || (({ int64_t alir_e158_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e158_1 = (int64_t)(intptr_t)((13LL)); int64_t alir_e158_r = (alir_e158_0  == alir_e158_1); alir_e158_r; })))))))))) {
alir_baris = 5243;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5244, ((((u_i < u_n)) && ({ int64_t alir_e159_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e159_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e159_r = (alir_e159_0  == alir_e159_1); alir_e159_r; }))))) {
alir_baris = 5245;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5246;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5247, ((((u_i < u_n)) && ({ int64_t alir_e160_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e160_1 = (int64_t)(intptr_t)((35LL)); int64_t alir_e160_r = (alir_e160_0  == alir_e160_1); alir_e160_r; }))))) {
alir_baris = 5248;
while ((alir_baris = 5248, ((((u_i < u_n)) && ({ int64_t alir_e161_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e161_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e161_r = (alir_e161_0  != alir_e161_1); alir_e161_r; }))))) {
alir_baris = 5249;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else {
alir_baris = 5252;
(void)(((((u_q)))) = ((((1LL)))));
}


}
alir_baris = 5255;
if ((alir_baris = 5255, ((((u_i >= u_n))) || (({ int64_t alir_e162_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e162_1 = (int64_t)(intptr_t)((59LL)); int64_t alir_e162_r = (alir_e162_0  != alir_e162_1); alir_e162_r; }))))) {
alir_baris = 5256;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor butuh ';'"))))), ((((u_line))))))))));
}
alir_baris = 5258;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5259;
(void)(((((u_relteks)))) = (((((int64_t)(intptr_t)alir_teks_dari_arr(((((u_imp_tmp)))), ((((0LL)))), ((((u_rlen)))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0]))))))));
alir_baris = 5260;
if ((alir_baris = 5260, ((({ int64_t alir_e163_0 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_relteks))))), (int64_t)(((((0LL)))))))); int64_t alir_e163_1 = (int64_t)(intptr_t)((47LL)); int64_t alir_e163_r = (alir_e163_0  == alir_e163_1); alir_e163_r; }))))) {
alir_baris = 5261;
(void)(((((u_child)))) = ((((u_relteks)))));
alir_baris = 5262;
(void)(((((u_imp_expand(((((u_child)))), ((((alir_addsub(u_depth, (int64_t)0, 1LL))))), ((((u_line))))))))));
alir_baris = 5263;
(void)(((((alir_bebas_teks(&(((((u_child)))))))))));
} else {
alir_baris = 5265;
(void)(((((u_child)))) = (((((int64_t)(intptr_t)alir_teks_gabung((const char *)(intptr_t)(((((u_dirteks))))), (const char *)(intptr_t)(((((u_relteks)))))))))));
alir_baris = 5266;
(void)(((((alir_bebas_teks(&(((((u_relteks)))))))))));
alir_baris = 5267;
(void)(((((u_imp_expand(((((u_child)))), ((((alir_addsub(u_depth, (int64_t)0, 1LL))))), ((((u_line))))))))));
alir_baris = 5268;
(void)(((((alir_bebas_teks(&(((((u_child)))))))))));
}
} else {
alir_baris = 5271;
(void)(((((u_seen)))) = ((((1LL)))));
alir_baris = 5272;
(void)(((((u_k)))) = ((((u_start)))));
alir_baris = 5273;
while ((alir_baris = 5273, ((((u_k < u_i)))))) {
alir_baris = 5274;
(void)(((((({ int64_t alir_q164_0 = ((((u_imp_at(((((u_depth)))), ((((u_k))))))))); int64_t alir_q164_1 = ((((u_line)))); u_imp_push_ex(alir_q164_0, alir_q164_1); }))))));
alir_baris = 5275;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
}
} else {
alir_baris = 5279;
(void)(((((u_seen)))) = ((((1LL)))));
alir_baris = 5280;
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
alir_baris = 5281;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}




}
alir_baris = 5284;
(void)(((((alir_bebas_teks(&(((((u_dirteks)))))))))));
alir_baris = 5285;
(void)(((((u_imp_depth)))) = ((((alir_addsub(u_imp_depth, (int64_t)1, 1LL))))));
alir_baris = 5286;
if ((alir_baris = 5286, ((((u_imp_hv_count >= 256LL)))))) {
alir_baris = 5287;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor terlalu banyak"))))), ((((u_from_line))))))))));
}
alir_baris = 5289;
(void)(((((u_imp_hv_off[alir_idx((int64_t)(((((u_imp_hv_count))))), (int64_t)(sizeof(u_imp_hv_off)/sizeof(u_imp_hv_off[0])))])))) = ((((u_imp_st_off[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))])))));
alir_baris = 5290;
(void)(((((u_imp_hv_len[alir_idx((int64_t)(((((u_imp_hv_count))))), (int64_t)(sizeof(u_imp_hv_len)/sizeof(u_imp_hv_len[0])))])))) = ((((u_imp_st_len[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))])))));
alir_baris = 5291;
(void)(((((u_imp_hv_count)))) = ((((alir_addsub(u_imp_hv_count, (int64_t)0, 1LL))))));
alir_baris = 5292;
return ((((0LL))));
    return 0;
}

int64_t u_imp_run(void) {
alir_baris = 5296;
int64_t u_i = 0;
alir_baris = 5297;
(void)(((((u_imp_depth)))) = ((((0LL)))));
alir_baris = 5298;
(void)(((((u_imp_pb_len)))) = ((((0LL)))));
alir_baris = 5299;
(void)(((((u_imp_hv_count)))) = ((((0LL)))));
alir_baris = 5300;
(void)(((((u_ex_len)))) = ((((0LL)))));
alir_baris = 5301;
if ((alir_baris = 5301, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 5302;
(void)(((((({ int64_t alir_q165_0 = ((((alir_arg((int64_t)(((((2LL)))))))))); int64_t alir_q165_1 = ((((0LL)))); int64_t alir_q165_2 = ((((0LL)))); u_imp_expand(alir_q165_0, alir_q165_1, alir_q165_2); }))))));
} else {
alir_baris = 5304;
(void)(((((({ int64_t alir_q166_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q166_1 = ((((0LL)))); int64_t alir_q166_2 = ((((0LL)))); u_imp_expand(alir_q166_0, alir_q166_1, alir_q166_2); }))))));
}
alir_baris = 5306;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5307;
while ((alir_baris = 5307, ((((u_i < u_ex_len)))))) {
alir_baris = 5308;
(void)(((((u_src[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))) = ((((u_ex[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_ex)/sizeof(u_ex[0])))])))));
alir_baris = 5309;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5311;
(void)(((((u_src_len)))) = ((((u_ex_len)))));
alir_baris = 5312;
return ((((0LL))));
    return 0;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    alir_argc = argc;
    alir_argv = argv;
alir_baris = 5315;
(void)(((((u_fast_mode)))) = ((((0LL)))));
alir_baris = 5316;
if ((alir_baris = 5316, ((((({ int64_t alir_q167_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q167_1 = ((((((int64_t)(intptr_t)"--fast"))))); alir_teks_eq((const char *)(intptr_t)(alir_q167_0), (const char *)(intptr_t)(alir_q167_1)); }))))))) {
alir_baris = 5317;
(void)(((((u_fast_mode)))) = ((((1LL)))));
alir_baris = 5318;
(void)(((((u_src_len)))) = ((((({ int64_t alir_q168_0 = ((((alir_arg((int64_t)(((((2LL)))))))))); int64_t alir_q168_2 = ((((1048576LL)))); alir_baca_file(alir_q168_0, ((((u_src)))), alir_q168_2, (int64_t)(sizeof(u_src)/sizeof(u_src[0]))); }))))));
} else {
alir_baris = 5320;
(void)(((((u_src_len)))) = ((((({ int64_t alir_q169_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q169_2 = ((((1048576LL)))); alir_baca_file(alir_q169_0, ((((u_src)))), alir_q169_2, (int64_t)(sizeof(u_src)/sizeof(u_src[0]))); }))))));
}
alir_baris = 5322;
if ((alir_baris = 5322, ((((u_src_len < 0LL)))))) {
alir_baris = 5323;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: cannot read input (missing file or larger than 1048576 bytes)\n")))))), "tulis_galat"), stderr))))));
alir_baris = 5324;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 5326;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5327;
while ((alir_baris = 5327, ((((u_i < u_src_len)))))) {
alir_baris = 5328;
if ((alir_baris = 5328, ((((u_src[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (0LL)))))) {
alir_baris = 5329;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: NUL byte in input\n")))))), "tulis_galat"), stderr))))));
alir_baris = 5330;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 5332;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5334;
if ((alir_baris = 5334, ((({ int64_t alir_e170_0 = (int64_t)(intptr_t)((u_is_pipeline())); int64_t alir_e170_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e170_r = (alir_e170_0  == alir_e170_1); alir_e170_r; }))))) {
alir_baris = 5335;
(void)(((((u_compile_pipeline())))));
alir_baris = 5336;
(void)(((((alir_tulis_arr(((((u_out)))), ((((0LL)))), ((((u_out_len)))), (int64_t)(sizeof(u_out)/sizeof(u_out[0]))))))));
alir_baris = 5337;
(void)(((((alir_keluar((int64_t)(((((0LL)))))))))));
}
alir_baris = 5339;
(void)(((((u_imp_run())))));
alir_baris = 5340;
(void)(((((u_uses_arg)))) = ((((0LL)))));
alir_baris = 5341;
(void)(((((u_uses_baca)))) = ((((0LL)))));
alir_baris = 5342;
(void)(((((u_uses_tulis)))) = ((((0LL)))));
alir_baris = 5343;
(void)(((((u_sig_extern)))) = ((((0LL)))));
alir_baris = 5344;
(void)(((((u_inc_count)))) = ((((0LL)))));
alir_baris = 5345;
(void)(((((u_sym_count)))) = ((((0LL)))));
alir_baris = 5346;
(void)(((((u_scope_depth)))) = ((((0LL)))));
alir_baris = 5347;
(void)(((((u_expr_depth)))) = ((((0LL)))));
alir_baris = 5348;
(void)(((((u_seq_id)))) = ((((0LL)))));
alir_baris = 5349;
(void)(((((u_fn_count)))) = ((((0LL)))));
alir_baris = 5350;
(void)(((((u_cur_ret)))) = ((((1LL)))));
alir_baris = 5351;
(void)(((((u_lex_all())))));
alir_baris = 5352;
(void)(((((u_scan_enums())))));
alir_baris = 5353;
(void)(((((u_scan_structs())))));
alir_baris = 5354;
(void)(((((u_scan_prototypes())))));
alir_baris = 5355;
(void)(((((u_prescan_globals())))));
alir_baris = 5356;
(void)(((((u_emit_program())))));
alir_baris = 5357;
(void)(((((u_assemble())))));
alir_baris = 5358;
(void)(((((alir_tulis_arr(((((u_out)))), ((((0LL)))), ((((u_out_len)))), (int64_t)(sizeof(u_out)/sizeof(u_out[0]))))))));
alir_baris = 5359;
(void)(((((alir_keluar((int64_t)(((((0LL)))))))))));
    return 0;
}
