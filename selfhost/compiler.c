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
int64_t u_pipe_add_ok(int64_t u_a, int64_t u_b);
int64_t u_pipe_sub_ok(int64_t u_a, int64_t u_b);
int64_t u_pipe_mul_ok(int64_t u_a, int64_t u_b);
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
int64_t u_lp_invalidate(void);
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
int64_t u_stmt_assign_kind(int64_t u_start);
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
int64_t u_tkind[262160LL];
int64_t u_tval[262160LL];
int64_t u_toff[262160LL];
int64_t u_tlen[262160LL];
int64_t u_tline[262160LL];
int64_t u_tmin[262160LL];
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
int64_t u_shared_scope;
int64_t u_cc_depth;
int64_t u_li_depth;
int64_t u_iv_depth;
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
alir_baris = 175;
if ((alir_baris = 175, ((((u_out_len >= 2097152LL)))))) {
alir_baris = 176;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: generated program too large\n")))))), "tulis_galat"), stderr))))));
alir_baris = 177;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 179;
(void)(({ int64_t *alir_p0 = &(((((u_out[alir_idx((int64_t)(((((u_out_len))))), (int64_t)(sizeof(u_out)/sizeof(u_out[0])))]))))); int64_t alir_v0 = (((((u_c))))); *alir_p0 = alir_v0; (void)0; }));
alir_baris = 180;
(void)(((((u_out_len)))) = ((((alir_addsub(u_out_len, (int64_t)0, 1LL))))));
alir_baris = 181;
return ((((0LL))));
    return 0;
}

int64_t u_emit_text(int64_t u_s) {
    (void)u_s;
alir_baris = 185;
int64_t u_n = 0;
alir_baris = 186;
int64_t u_len = 0;
alir_baris = 187;
int64_t u_c = 0;
alir_baris = 188;
(void)(((((u_n)))) = ((((0LL)))));
alir_baris = 189;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 190;
while ((alir_baris = 190, ((((u_n < u_len)))))) {
alir_baris = 191;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_n)))))))))));
alir_baris = 192;
(void)(((((u_emit_char(((((u_c))))))))));
alir_baris = 193;
(void)(((((u_n)))) = ((((alir_addsub(u_n, (int64_t)0, 1LL))))));
}
alir_baris = 195;
return ((((0LL))));
    return 0;
}

int64_t u_emit_int(int64_t u_value) {
    (void)u_value;
alir_baris = 199;
int64_t u_digits[32LL] = {0};
alir_baris = 200;
int64_t u_count = 0;
alir_baris = 201;
int64_t u_negative = 0;
alir_baris = 202;
if ((alir_baris = 202, ((((u_value) == (alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))))) {
alir_baris = 203;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"(-9223372036854775807LL - 1LL)")))))))))));
alir_baris = 204;
return ((((0LL))));
}
alir_baris = 206;
(void)(((((u_negative)))) = ((((0LL)))));
alir_baris = 207;
if ((alir_baris = 207, ((((u_value < 0LL)))))) {
alir_baris = 208;
(void)(((((u_negative)))) = ((((1LL)))));
alir_baris = 209;
(void)(((((u_value)))) = ((((alir_addsub(0LL, (int64_t)1, u_value))))));
}
alir_baris = 211;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 212;
if ((alir_baris = 212, ((((u_value) == (0LL)))))) {
alir_baris = 213;
(void)(((((u_emit_char(((((48LL))))))))));
}
alir_baris = 215;
while ((alir_baris = 215, ((((u_value > 0LL)))))) {
alir_baris = 216;
(void)(({ int64_t *alir_p1 = &(((((u_digits[alir_idx((int64_t)(((((u_count))))), (int64_t)(sizeof(u_digits)/sizeof(u_digits[0])))]))))); int64_t alir_v1 = (((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL)))))))))))); *alir_p1 = alir_v1; (void)0; }));
alir_baris = 217;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 218;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 220;
if ((alir_baris = 220, ((((u_negative) == (1LL)))))) {
alir_baris = 221;
(void)(((((u_emit_char(((((45LL))))))))));
}
alir_baris = 223;
while ((alir_baris = 223, ((((u_count > 0LL)))))) {
alir_baris = 224;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)1, 1LL))))));
alir_baris = 225;
(void)(((((u_emit_char(((((u_digits[alir_idx((int64_t)(((((u_count))))), (int64_t)(sizeof(u_digits)/sizeof(u_digits[0])))]))))))))));
}
alir_baris = 227;
return ((((0LL))));
    return 0;
}

int64_t u_emit_op(int64_t u_op) {
    (void)u_op;
alir_baris = 231;
if ((alir_baris = 231, ((((u_op) == (0LL)))))) {
alir_baris = 232;
(void)(((((u_emit_char(((((43LL))))))))));
} else if ((alir_baris = 233, ((((u_op) == (1LL)))))) {
alir_baris = 234;
(void)(((((u_emit_char(((((45LL))))))))));
} else if ((alir_baris = 235, ((((u_op) == (2LL)))))) {
alir_baris = 236;
(void)(((((u_emit_char(((((42LL))))))))));
} else {
alir_baris = 238;
(void)(((((u_emit_char(((((47LL))))))))));
}


alir_baris = 240;
return ((((0LL))));
    return 0;
}

int64_t u_skip_ws(void) {
alir_baris = 244;
int64_t u_c = 0;
alir_baris = 245;
while ((alir_baris = 245, ((((u_pos < u_src_len)))))) {
alir_baris = 246;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 247;
if ((alir_baris = 247, ((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (10LL))) || (((u_c) == (13LL)))))) {
alir_baris = 248;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
} else {
alir_baris = 250;
return ((((0LL))));
}
}
alir_baris = 253;
return ((((0LL))));
    return 0;
}

int64_t u_match_word(int64_t u_word) {
    (void)u_word;
alir_baris = 257;
int64_t u_n = 0;
alir_baris = 258;
int64_t u_len = 0;
alir_baris = 259;
int64_t u_c = 0;
alir_baris = 260;
(void)(((((u_n)))) = ((((0LL)))));
alir_baris = 261;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_word)))))))))));
alir_baris = 262;
while ((alir_baris = 262, ((((u_n < u_len)))))) {
alir_baris = 263;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_word))))), (int64_t)(((((u_n)))))))))));
alir_baris = 264;
if ((alir_baris = 264, ((((alir_addsub(u_pos, (int64_t)0, u_n) >= u_src_len)))))) {
alir_baris = 265;
return ((((0LL))));
}
alir_baris = 267;
if ((alir_baris = 267, ((((u_src[alir_idx((int64_t)(((((alir_addsub(u_pos, (int64_t)0, u_n)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (u_c)))))) {
alir_baris = 268;
return ((((0LL))));
}
alir_baris = 270;
(void)(((((u_n)))) = ((((alir_addsub(u_n, (int64_t)0, 1LL))))));
}
alir_baris = 272;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, u_n))))));
alir_baris = 273;
return ((((1LL))));
alir_baris = 274;
return ((((0LL))));
    return 0;
}

int64_t u_match_arrow(void) {
alir_baris = 278;
if ((alir_baris = 278, ((((alir_addsub(u_pos, (int64_t)0, 1LL) >= u_src_len)))))) {
alir_baris = 279;
return ((((0LL))));
}
alir_baris = 281;
if ((alir_baris = 281, ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (45LL)))))) {
alir_baris = 282;
return ((((0LL))));
}
alir_baris = 284;
if ((alir_baris = 284, ((((u_src[alir_idx((int64_t)(((((alir_addsub(u_pos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (62LL)))))) {
alir_baris = 285;
return ((((0LL))));
}
alir_baris = 287;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 2LL))))));
alir_baris = 288;
return ((((1LL))));
    return 0;
}

int64_t u_read_int(void) {
alir_baris = 292;
int64_t u_sign = 0;
alir_baris = 293;
int64_t u_value = 0;
alir_baris = 294;
int64_t u_c = 0;
alir_baris = 295;
int64_t u_digits = 0;
alir_baris = 296;
int64_t u_digit = 0;
alir_baris = 297;
(void)(((((u_sign)))) = ((((1LL)))));
alir_baris = 298;
(void)(((((u_value)))) = ((((0LL)))));
alir_baris = 299;
(void)(((((u_digits)))) = ((((0LL)))));
alir_baris = 300;
(void)(((((u_failed)))) = ((((0LL)))));
alir_baris = 301;
if ((alir_baris = 301, ((((u_pos < u_src_len)))))) {
alir_baris = 302;
if ((alir_baris = 302, ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL)))))) {
alir_baris = 303;
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 304;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
}
}
alir_baris = 307;
while ((alir_baris = 307, ((((u_pos < u_src_len)))))) {
alir_baris = 308;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 309;
if ((alir_baris = 309, ((((u_c < 48LL))) || (((u_c > 57LL)))))) {
alir_baris = 310;
if ((alir_baris = 310, ((((u_digits) == (0LL)))))) {
alir_baris = 311;
(void)(((((u_failed)))) = ((((1LL)))));
}
alir_baris = 313;
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
}
alir_baris = 315;
(void)(((((u_digit)))) = ((((alir_addsub(u_c, (int64_t)1, 48LL))))));
alir_baris = 316;
(void)(((((u_digits)))) = ((((alir_addsub(u_digits, (int64_t)0, 1LL))))));
alir_baris = 317;
if ((alir_baris = 317, ((((u_value > 922337203685477580LL)))))) {
alir_baris = 318;
(void)(((((u_failed)))) = ((((1LL)))));
} else if ((alir_baris = 319, ((((u_value) == (922337203685477580LL)))))) {
alir_baris = 320;
if ((alir_baris = 320, ((((u_sign) == (1LL)))))) {
alir_baris = 321;
if ((alir_baris = 321, ((((u_digit > 7LL)))))) {
alir_baris = 322;
(void)(((((u_failed)))) = ((((1LL)))));
}
} else {
alir_baris = 325;
if ((alir_baris = 325, ((((u_digit > 8LL)))))) {
alir_baris = 326;
(void)(((((u_failed)))) = ((((1LL)))));
} else if ((alir_baris = 327, ((((u_digit) == (8LL)))))) {
alir_baris = 328;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
alir_baris = 329;
if ((alir_baris = 329, ((((u_pos < u_src_len)))))) {
alir_baris = 330;
if ((alir_baris = 330, ((((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))] >= 48LL)) && ((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))] <= 57LL)))))) {
alir_baris = 331;
(void)(((((u_failed)))) = ((((1LL)))));
alir_baris = 332;
while ((alir_baris = 332, ((((u_pos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))] >= 48LL)) && ((u_src[alir_idx((int64_t)(((((u_pos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))] <= 57LL)))))) {
alir_baris = 333;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
}
alir_baris = 335;
return ((((0LL))));
}
}
alir_baris = 338;
return ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL)))));
}

}
}

alir_baris = 342;
if ((alir_baris = 342, ((((u_failed) == (0LL)))))) {
alir_baris = 343;
(void)(((((u_value)))) = ((((alir_addsub(alir_muldivmod(u_value, (int64_t)0, 10LL), (int64_t)0, u_digit))))));
}
alir_baris = 345;
(void)(((((u_pos)))) = ((((alir_addsub(u_pos, (int64_t)0, 1LL))))));
}
alir_baris = 347;
if ((alir_baris = 347, ((((u_digits) == (0LL)))))) {
alir_baris = 348;
(void)(((((u_failed)))) = ((((1LL)))));
}
alir_baris = 350;
return ((((alir_muldivmod(u_sign, (int64_t)0, u_value)))));
    return 0;
}

int64_t u_read_op(void) {
alir_baris = 354;
if ((alir_baris = 354, ((((u_match_word(((((((int64_t)(intptr_t)"tambah")))))))))))) {
alir_baris = 355;
return ((((0LL))));
}
alir_baris = 357;
if ((alir_baris = 357, ((((u_match_word(((((((int64_t)(intptr_t)"kurang")))))))))))) {
alir_baris = 358;
return ((((1LL))));
}
alir_baris = 360;
if ((alir_baris = 360, ((((u_match_word(((((((int64_t)(intptr_t)"kali")))))))))))) {
alir_baris = 361;
return ((((2LL))));
}
alir_baris = 363;
if ((alir_baris = 363, ((((u_match_word(((((((int64_t)(intptr_t)"bagi")))))))))))) {
alir_baris = 364;
return ((((3LL))));
}
alir_baris = 366;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_parse_stages(void) {
alir_baris = 370;
int64_t u_op = 0;
alir_baris = 371;
int64_t u_argument = 0;
alir_baris = 372;
(void)(((((u_stage_count)))) = ((((0LL)))));
alir_baris = 373;
(void)(((((u_skip_ws())))));
alir_baris = 374;
(void)(((((u_start)))) = ((((u_read_int())))));
alir_baris = 375;
if ((alir_baris = 375, ((((u_failed) == (1LL)))))) {
alir_baris = 376;
return ((((1LL))));
}
alir_baris = 378;
while ((alir_baris = 378, ((((1LL)))))) {
alir_baris = 379;
(void)(((((u_skip_ws())))));
alir_baris = 380;
if ((alir_baris = 380, ((({ int64_t alir_e2_0 = (int64_t)(intptr_t)((u_match_arrow())); int64_t alir_e2_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e2_r = (alir_e2_0  == alir_e2_1); alir_e2_r; }))))) {
alir_baris = 381;
return ((((2LL))));
}
alir_baris = 383;
(void)(((((u_skip_ws())))));
alir_baris = 384;
if ((alir_baris = 384, ((((u_match_word(((((((int64_t)(intptr_t)"cetak")))))))))))) {
alir_baris = 385;
(void)(((((u_skip_ws())))));
alir_baris = 386;
if ((alir_baris = 386, ((((u_pos) != (u_src_len)))))) {
alir_baris = 387;
return ((((3LL))));
}
alir_baris = 389;
return ((((0LL))));
}
alir_baris = 391;
(void)(((((u_op)))) = ((((u_read_op())))));
alir_baris = 392;
if ((alir_baris = 392, ((((u_op < 0LL)))))) {
alir_baris = 393;
return ((((4LL))));
}
alir_baris = 395;
(void)(((((u_skip_ws())))));
alir_baris = 396;
(void)(((((u_argument)))) = ((((u_read_int())))));
alir_baris = 397;
if ((alir_baris = 397, ((((u_failed) == (1LL)))))) {
alir_baris = 398;
return ((((5LL))));
}
alir_baris = 400;
if ((alir_baris = 400, ((((u_stage_count >= 512LL)))))) {
alir_baris = 401;
return ((((6LL))));
}
alir_baris = 403;
(void)(({ int64_t *alir_p3 = &(((((u_ops[alir_idx((int64_t)(((((u_stage_count))))), (int64_t)(sizeof(u_ops)/sizeof(u_ops[0])))]))))); int64_t alir_v3 = (((((u_op))))); *alir_p3 = alir_v3; (void)0; }));
alir_baris = 404;
(void)(({ int64_t *alir_p4 = &(((((u_args[alir_idx((int64_t)(((((u_stage_count))))), (int64_t)(sizeof(u_args)/sizeof(u_args[0])))]))))); int64_t alir_v4 = (((((u_argument))))); *alir_p4 = alir_v4; (void)0; }));
alir_baris = 405;
(void)(((((u_stage_count)))) = ((((alir_addsub(u_stage_count, (int64_t)0, 1LL))))));
}
alir_baris = 407;
return ((((0LL))));
    return 0;
}

int64_t u_pipe_add_ok(int64_t u_a, int64_t u_b) {
    (void)u_a;
    (void)u_b;
alir_baris = 411;
if ((alir_baris = 411, ((((u_b > 0LL)) && ((u_a > alir_addsub(9223372036854775807LL, (int64_t)1, u_b))))))) {
alir_baris = 412;
return ((((0LL))));
}
alir_baris = 414;
if ((alir_baris = 414, ((((u_b < 0LL)) && ((u_a < alir_addsub((((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL)))))), (int64_t)1, u_b))))))) {
alir_baris = 415;
return ((((0LL))));
}
alir_baris = 417;
return ((((1LL))));
    return 0;
}

int64_t u_pipe_sub_ok(int64_t u_a, int64_t u_b) {
    (void)u_a;
    (void)u_b;
alir_baris = 421;
if ((alir_baris = 421, ((((u_b > 0LL)) && ((u_a < alir_addsub((((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL)))))), (int64_t)0, u_b))))))) {
alir_baris = 422;
return ((((0LL))));
}
alir_baris = 424;
if ((alir_baris = 424, ((((u_b < 0LL)) && ((u_a > alir_addsub(9223372036854775807LL, (int64_t)0, u_b))))))) {
alir_baris = 425;
return ((((0LL))));
}
alir_baris = 427;
return ((((1LL))));
    return 0;
}

int64_t u_pipe_mul_ok(int64_t u_a, int64_t u_b) {
    (void)u_a;
    (void)u_b;
alir_baris = 431;
int64_t u_mn = 0;
alir_baris = 432;
int64_t u_mx = 0;
alir_baris = 433;
(void)(((((u_mn)))) = ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))));
alir_baris = 434;
(void)(((((u_mx)))) = ((((9223372036854775807LL)))));
alir_baris = 435;
if ((alir_baris = 435, ((((u_a) == (0LL))) || (((u_b) == (0LL)))))) {
alir_baris = 436;
return ((((1LL))));
}
alir_baris = 438;
if ((alir_baris = 438, ((((u_b > 0LL)))))) {
alir_baris = 439;
if ((alir_baris = 439, ((((u_a > 0LL)))))) {
alir_baris = 440;
if ((alir_baris = 440, ((((u_a > alir_muldivmod(u_mx, (int64_t)1, u_b))))))) {
alir_baris = 441;
return ((((0LL))));
}
} else {
alir_baris = 444;
if ((alir_baris = 444, ((((u_a < alir_muldivmod(u_mn, (int64_t)1, u_b))))))) {
alir_baris = 445;
return ((((0LL))));
}
}
} else {
alir_baris = 449;
if ((alir_baris = 449, ((((u_a > 0LL)))))) {
alir_baris = 450;
if ((alir_baris = 450, ((((u_b < alir_muldivmod(u_mn, (int64_t)1, u_a))))))) {
alir_baris = 451;
return ((((0LL))));
}
} else {
alir_baris = 454;
if ((alir_baris = 454, ((((u_a < alir_muldivmod(u_mx, (int64_t)1, u_b))))))) {
alir_baris = 455;
return ((((0LL))));
}
}
}
alir_baris = 459;
return ((((1LL))));
    return 0;
}

int64_t u_compile_pipeline(void) {
alir_baris = 463;
int64_t u_value = 0;
alir_baris = 464;
int64_t u_op = 0;
alir_baris = 465;
int64_t u_arg = 0;
alir_baris = 466;
(void)(((((u_pos)))) = ((((0LL)))));
alir_baris = 467;
(void)(((((u_out_len)))) = ((((0LL)))));
alir_baris = 468;
(void)(((((u_status)))) = ((((u_parse_stages())))));
alir_baris = 469;
if ((alir_baris = 469, ((((u_status) != (0LL)))))) {
alir_baris = 470;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: invalid pipeline input\n")))))), "tulis_galat"), stderr))))));
alir_baris = 471;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 473;
if ((alir_baris = 473, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 474;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"#include <stdio.h>\n")))))))))));
alir_baris = 475;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"int main(void) {\n")))))))))));
alir_baris = 476;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"    printf(\"%lld\\n\", (long long)(")))))))))));
alir_baris = 477;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 478;
while ((alir_baris = 478, ((((u_i < u_stage_count)))))) {
alir_baris = 479;
(void)(((((u_emit_char(((((40LL))))))))));
alir_baris = 480;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 482;
(void)(((((u_emit_int(((((u_start))))))))));
alir_baris = 483;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 484;
while ((alir_baris = 484, ((((u_i < u_stage_count)))))) {
alir_baris = 485;
(void)(((((u_emit_char(((((32LL))))))))));
alir_baris = 486;
(void)(((((u_emit_op(((((u_ops[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_ops)/sizeof(u_ops[0])))]))))))))));
alir_baris = 487;
(void)(((((u_emit_char(((((32LL))))))))));
alir_baris = 488;
(void)(((((u_emit_int(((((u_args[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_args)/sizeof(u_args[0])))]))))))))));
alir_baris = 489;
(void)(((((u_emit_char(((((41LL))))))))));
alir_baris = 490;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 492;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"));\n    return 0;\n}\n")))))))))));
alir_baris = 493;
return ((((0LL))));
}
alir_baris = 495;
(void)(((((u_value)))) = ((((u_start)))));
alir_baris = 496;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 497;
while ((alir_baris = 497, ((((u_i < u_stage_count)))))) {
alir_baris = 498;
(void)(((((u_op)))) = ((((u_ops[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_ops)/sizeof(u_ops[0])))])))));
alir_baris = 499;
(void)(((((u_arg)))) = ((((u_args[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_args)/sizeof(u_args[0])))])))));
alir_baris = 500;
if ((alir_baris = 500, ((((u_op) == (0LL)))))) {
alir_baris = 501;
if ((alir_baris = 501, ((({ int64_t alir_e5_0 = (int64_t)(intptr_t)((u_pipe_add_ok(((((u_value)))), ((((u_arg))))))); int64_t alir_e5_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e5_r = (alir_e5_0  == alir_e5_1); alir_e5_r; }))))) {
alir_baris = 502;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: integer overflow in pipeline\n")))))), "tulis_galat"), stderr))))));
alir_baris = 503;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 505;
(void)(((((u_value)))) = ((((alir_addsub(u_value, (int64_t)0, u_arg))))));
} else if ((alir_baris = 506, ((((u_op) == (1LL)))))) {
alir_baris = 507;
if ((alir_baris = 507, ((({ int64_t alir_e6_0 = (int64_t)(intptr_t)((u_pipe_sub_ok(((((u_value)))), ((((u_arg))))))); int64_t alir_e6_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e6_r = (alir_e6_0  == alir_e6_1); alir_e6_r; }))))) {
alir_baris = 508;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: integer overflow in pipeline\n")))))), "tulis_galat"), stderr))))));
alir_baris = 509;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 511;
(void)(((((u_value)))) = ((((alir_addsub(u_value, (int64_t)1, u_arg))))));
} else if ((alir_baris = 512, ((((u_op) == (2LL)))))) {
alir_baris = 513;
if ((alir_baris = 513, ((({ int64_t alir_e7_0 = (int64_t)(intptr_t)((u_pipe_mul_ok(((((u_value)))), ((((u_arg))))))); int64_t alir_e7_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e7_r = (alir_e7_0  == alir_e7_1); alir_e7_r; }))))) {
alir_baris = 514;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: integer overflow in pipeline\n")))))), "tulis_galat"), stderr))))));
alir_baris = 515;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 517;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)0, u_arg))))));
} else {
alir_baris = 519;
if ((alir_baris = 519, ((((u_arg) == (0LL)))))) {
alir_baris = 520;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: division by zero in pipeline\n")))))), "tulis_galat"), stderr))))));
alir_baris = 521;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 523;
if ((alir_baris = 523, ((((u_value) == (alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))) && ((u_arg) == (alir_addsub(0LL, (int64_t)1, 1LL))))))) {
alir_baris = 524;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: integer overflow in pipeline\n")))))), "tulis_galat"), stderr))))));
alir_baris = 525;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 527;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, u_arg))))));
}


alir_baris = 529;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 531;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"#include <stdio.h>\n")))))))))));
alir_baris = 532;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"int main(void) {\n")))))))))));
alir_baris = 533;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"    printf(\"%lld\\n\", (long long)(")))))))))));
alir_baris = 534;
(void)(((((u_emit_int(((((u_value))))))))));
alir_baris = 535;
(void)(((((u_emit_text(((((((int64_t)(intptr_t)"));\n    return 0;\n}\n")))))))))));
alir_baris = 536;
return ((((0LL))));
    return 0;
}

int64_t u_is_pipeline(void) {
alir_baris = 540;
int64_t u_k = 0;
alir_baris = 541;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 542;
while ((alir_baris = 542, ((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && (((((((u_src[((((u_k))))]) == (32LL))) || (((u_src[((((u_k))))]) == (9LL))) || (((u_src[((((u_k))))]) == (10LL))) || (((u_src[((((u_k))))]) == (13LL))))))))))) {
alir_baris = 543;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 545;
if ((alir_baris = 545, ((((u_k < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL)))))) {
alir_baris = 546;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 548;
if ((alir_baris = 548, ((((u_k >= u_src_len))) || ((((!u_is_digit(((((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))))))) {
alir_baris = 549;
return ((((0LL))));
}
alir_baris = 551;
while ((alir_baris = 551, ((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && ((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))))))))) {
alir_baris = 552;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 554;
while ((alir_baris = 554, ((((u_k >= 0LL)) && ((u_k < 1048576LL)) && ((u_k < u_src_len)) && (((((((u_src[((((u_k))))]) == (32LL))) || (((u_src[((((u_k))))]) == (9LL))) || (((u_src[((((u_k))))]) == (10LL))) || (((u_src[((((u_k))))]) == (13LL))))))))))) {
alir_baris = 555;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 557;
if ((alir_baris = 557, ((((alir_addsub(u_k, (int64_t)0, 1LL) < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (45LL)) && ((u_src[alir_idx((int64_t)(((((alir_addsub(u_k, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (62LL)))))) {
alir_baris = 558;
return ((((1LL))));
}
alir_baris = 560;
return ((((0LL))));
    return 0;
}

int64_t u_fail(int64_t u_message) {
    (void)u_message;
alir_baris = 564;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: line ")))))), "tulis_galat"), stderr))))));
alir_baris = 565;
(void)(((((fprintf(stderr, "%lld", (long long)(((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))))))))));
alir_baris = 566;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)": ")))))), "tulis_galat"), stderr))))));
alir_baris = 567;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((u_message))))), "tulis_galat"), stderr))))));
alir_baris = 568;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
alir_baris = 569;
return ((((0LL))));
    return 0;
}

int64_t u_is_letter(int64_t u_c) {
    (void)u_c;
alir_baris = 573;
if ((alir_baris = 573, ((((u_c >= 97LL)) && ((u_c <= 122LL)))))) {
alir_baris = 574;
return ((((1))));
}
alir_baris = 576;
if ((alir_baris = 576, ((((u_c >= 65LL)) && ((u_c <= 90LL)))))) {
alir_baris = 577;
return ((((1))));
}
alir_baris = 579;
if ((alir_baris = 579, ((((u_c) == (95LL)))))) {
alir_baris = 580;
return ((((1))));
}
alir_baris = 582;
return ((((0))));
    return 0;
}

int64_t u_is_digit(int64_t u_c) {
    (void)u_c;
alir_baris = 586;
if ((alir_baris = 586, ((((u_c >= 48LL)) && ((u_c <= 57LL)))))) {
alir_baris = 587;
return ((((1))));
}
alir_baris = 589;
return ((((0))));
    return 0;
}

int64_t u_push_tok(int64_t u_kind, int64_t u_value, int64_t u_off, int64_t u_length) {
    (void)u_kind;
    (void)u_value;
    (void)u_off;
    (void)u_length;
alir_baris = 593;
if ((alir_baris = 593, ((((u_tcount >= 262144LL)))))) {
alir_baris = 594;
(void)(((((u_fail(((((((int64_t)(intptr_t)"input has too many tokens\n")))))))))));
}
alir_baris = 596;
(void)(({ int64_t *alir_p8 = &(((((u_tkind[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]))))); int64_t alir_v8 = (((((u_kind))))); *alir_p8 = alir_v8; (void)0; }));
alir_baris = 597;
(void)(({ int64_t *alir_p9 = &(((((u_tval[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]))))); int64_t alir_v9 = (((((u_value))))); *alir_p9 = alir_v9; (void)0; }));
alir_baris = 598;
(void)(({ int64_t *alir_p10 = &(((((u_toff[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))]))))); int64_t alir_v10 = (((((u_off))))); *alir_p10 = alir_v10; (void)0; }));
alir_baris = 599;
(void)(({ int64_t *alir_p11 = &(((((u_tlen[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]))))); int64_t alir_v11 = (((((u_length))))); *alir_p11 = alir_v11; (void)0; }));
alir_baris = 600;
(void)(({ int64_t *alir_p12 = &(((((u_tline[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))]))))); int64_t alir_v12 = (((((u_line))))); *alir_p12 = alir_v12; (void)0; }));
alir_baris = 601;
(void)(({ int64_t *alir_p13 = &(((((u_tmin[alir_idx((int64_t)(((((u_tcount))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]))))); int64_t alir_v13 = (((((0LL))))); *alir_p13 = alir_v13; (void)0; }));
alir_baris = 602;
(void)(((((u_tcount)))) = ((((alir_addsub(u_tcount, (int64_t)0, 1LL))))));
alir_baris = 603;
return ((((0LL))));
    return 0;
}

int64_t u_text_eq(int64_t u_off, int64_t u_length, int64_t u_literal) {
    (void)u_off;
    (void)u_length;
    (void)u_literal;
alir_baris = 607;
int64_t u_k = 0;
alir_baris = 608;
int64_t u_c = 0;
alir_baris = 609;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 610;
if ((alir_baris = 610, ((({ int64_t alir_e14_0 = (int64_t)(intptr_t)((u_length)); int64_t alir_e14_1 = (int64_t)(intptr_t)((alir_teks_panjang((const char *)(intptr_t)(((((u_literal)))))))); int64_t alir_e14_r = (alir_e14_0  != alir_e14_1); alir_e14_r; }))))) {
alir_baris = 611;
return ((((0LL))));
}
alir_baris = 613;
while ((alir_baris = 613, ((((u_k < u_length)))))) {
alir_baris = 614;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_literal))))), (int64_t)(((((u_k)))))))))));
alir_baris = 615;
if ((alir_baris = 615, ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_c)))))) {
alir_baris = 616;
return ((((0LL))));
}
alir_baris = 618;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 620;
return ((((1LL))));
    return 0;
}

int64_t u_kw_kind(int64_t u_off, int64_t u_length) {
    (void)u_off;
    (void)u_length;
alir_baris = 624;
if ((alir_baris = 624, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"fungsi")))))))))))) {
alir_baris = 625;
return ((((29LL))));
}
alir_baris = 627;
if ((alir_baris = 627, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"state")))))))))))) {
alir_baris = 628;
return ((((30LL))));
}
alir_baris = 630;
if ((alir_baris = 630, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"int")))))))))))) {
alir_baris = 631;
return ((((31LL))));
}
alir_baris = 633;
if ((alir_baris = 633, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"jika")))))))))))) {
alir_baris = 634;
return ((((32LL))));
}
alir_baris = 636;
if ((alir_baris = 636, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"selain")))))))))))) {
alir_baris = 637;
return ((((33LL))));
}
alir_baris = 639;
if ((alir_baris = 639, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"selama")))))))))))) {
alir_baris = 640;
return ((((34LL))));
}
alir_baris = 642;
if ((alir_baris = 642, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"kembali")))))))))))) {
alir_baris = 643;
return ((((35LL))));
}
alir_baris = 645;
if ((alir_baris = 645, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"teks")))))))))))) {
alir_baris = 646;
return ((((36LL))));
}
alir_baris = 648;
if ((alir_baris = 648, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"bool")))))))))))) {
alir_baris = 649;
return ((((37LL))));
}
alir_baris = 651;
if ((alir_baris = 651, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"benar")))))))))))) {
alir_baris = 652;
return ((((38LL))));
}
alir_baris = 654;
if ((alir_baris = 654, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"salah")))))))))))) {
alir_baris = 655;
return ((((39LL))));
}
alir_baris = 657;
if ((alir_baris = 657, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"struktur")))))))))))) {
alir_baris = 658;
return ((((40LL))));
}
alir_baris = 660;
if ((alir_baris = 660, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"enum")))))))))))) {
alir_baris = 661;
return ((((42LL))));
}
alir_baris = 663;
if ((alir_baris = 663, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"sertakan")))))))))))) {
alir_baris = 664;
return ((((43LL))));
}
alir_baris = 666;
if ((alir_baris = 666, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"ekstern")))))))))))) {
alir_baris = 667;
return ((((44LL))));
}
alir_baris = 669;
if ((alir_baris = 669, ((((u_text_eq(((((u_off)))), ((((u_length)))), ((((((int64_t)(intptr_t)"ptr")))))))))))) {
alir_baris = 670;
return ((((45LL))));
}
alir_baris = 672;
return ((((3LL))));
    return 0;
}

int64_t u_lex_string(void) {
alir_baris = 676;
int64_t u_c = 0;
alir_baris = 677;
int64_t u_off = 0;
alir_baris = 678;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 679;
(void)(((((u_off)))) = ((((u_text_len)))));
alir_baris = 680;
while ((alir_baris = 680, ((((1LL)))))) {
alir_baris = 681;
if ((alir_baris = 681, ((((u_spos >= u_src_len)))))) {
alir_baris = 682;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unterminated string\n")))))))))));
}
alir_baris = 684;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 685;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 686;
if ((alir_baris = 686, ((((u_c) == (34LL)))))) {
alir_baris = 687;
(void)(((((u_push_tok(((((2LL)))), ((((0LL)))), ((((u_off)))), ((((alir_addsub(u_text_len, (int64_t)1, u_off)))))))))));
alir_baris = 688;
return ((((0LL))));
}
alir_baris = 690;
if ((alir_baris = 690, ((((u_c) == (10LL))) || (((u_c) == (13LL)))))) {
alir_baris = 691;
(void)(((((u_fail(((((((int64_t)(intptr_t)"newline inside string\n")))))))))));
}
alir_baris = 693;
if ((alir_baris = 693, ((((u_c) == (92LL)))))) {
alir_baris = 694;
if ((alir_baris = 694, ((((u_spos >= u_src_len)))))) {
alir_baris = 695;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unterminated string\n")))))))))));
}
alir_baris = 697;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 698;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 699;
if ((alir_baris = 699, ((((u_c) == (110LL)))))) {
alir_baris = 700;
(void)(((((u_c)))) = ((((10LL)))));
} else if ((alir_baris = 701, ((((u_c) == (114LL)))))) {
alir_baris = 702;
(void)(((((u_c)))) = ((((13LL)))));
} else if ((alir_baris = 703, ((((u_c) == (116LL)))))) {
alir_baris = 704;
(void)(((((u_c)))) = ((((9LL)))));
} else if ((alir_baris = 705, ((((u_c) == (92LL)))))) {
alir_baris = 706;
(void)(((((u_c)))) = ((((92LL)))));
} else if ((alir_baris = 707, ((((u_c) == (34LL)))))) {
alir_baris = 708;
(void)(((((u_c)))) = ((((34LL)))));
} else {
alir_baris = 710;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bad string escape\n")))))))))));
}




}
alir_baris = 713;
if ((alir_baris = 713, (((((((((u_c < 32LL)) && ((u_c) != (10LL)) && ((u_c) != (13LL)) && ((u_c) != (9LL)))))))) || (((u_c > 126LL)))))) {
alir_baris = 714;
(void)(((((u_fail(((((((int64_t)(intptr_t)"string must use printable ASCII\n")))))))))));
}
alir_baris = 716;
if ((alir_baris = 716, ((((u_text_len >= 2097152LL)))))) {
alir_baris = 717;
(void)(((((u_fail(((((((int64_t)(intptr_t)"text buffer full\n")))))))))));
}
alir_baris = 719;
(void)(({ int64_t *alir_p15 = &(((((u_txt[alir_idx((int64_t)(((((u_text_len))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))); int64_t alir_v15 = (((((u_c))))); *alir_p15 = alir_v15; (void)0; }));
alir_baris = 720;
(void)(((((u_text_len)))) = ((((alir_addsub(u_text_len, (int64_t)0, 1LL))))));
}
alir_baris = 722;
return ((((0LL))));
    return 0;
}

int64_t u_lex_all(void) {
alir_baris = 726;
int64_t u_c = 0;
alir_baris = 727;
int64_t u_off = 0;
alir_baris = 728;
int64_t u_val = 0;
alir_baris = 729;
int64_t u_k = 0;
alir_baris = 730;
int64_t u_len = 0;
alir_baris = 731;
int64_t u_exact = 0;
alir_baris = 732;
(void)(((((u_tcount)))) = ((((0LL)))));
alir_baris = 733;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 734;
(void)(((((u_text_len)))) = ((((0LL)))));
alir_baris = 735;
(void)(((((u_spos)))) = ((((0LL)))));
alir_baris = 736;
(void)(((((u_line)))) = ((((1LL)))));
alir_baris = 737;
while ((alir_baris = 737, ((((u_spos < u_src_len)))))) {
alir_baris = 738;
(void)(((((u_c)))) = ((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))));
alir_baris = 739;
if ((alir_baris = 739, ((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (13LL))) || (((u_c) == (10LL)))))) {
alir_baris = 740;
if ((alir_baris = 740, ((((u_c) == (10LL)))))) {
alir_baris = 741;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}
alir_baris = 743;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 744, ((((u_c) == (35LL)))))) {
alir_baris = 745;
while ((alir_baris = 745, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) != (10LL)))))) {
alir_baris = 746;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 748, ((((u_is_digit(((((u_c))))))))))) {
alir_baris = 749;
(void)(((((u_off)))) = ((((u_spos)))));
alir_baris = 750;
while ((alir_baris = 750, ((((u_spos < u_src_len)) && ((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))))))))) {
alir_baris = 751;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
alir_baris = 753;
(void)(((((u_len)))) = ((((alir_addsub(u_spos, (int64_t)1, u_off))))));
alir_baris = 754;
(void)(((((u_k)))) = ((((u_off)))));
alir_baris = 755;
while ((alir_baris = 755, ((((u_k < alir_addsub(u_spos, (int64_t)1, 1LL))) && ((u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (48LL)))))) {
alir_baris = 756;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 758;
(void)(((((u_off)))) = ((((u_k)))));
alir_baris = 759;
(void)(((((u_len)))) = ((((alir_addsub(u_spos, (int64_t)1, u_off))))));
alir_baris = 760;
if ((alir_baris = 760, ((((u_len) == (19LL)))))) {
alir_baris = 761;
(void)(((((u_exact)))) = ((((1LL)))));
alir_baris = 762;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 763;
while ((alir_baris = 763, ((((u_k < 19LL)))))) {
alir_baris = 764;
if ((alir_baris = 764, ((({ int64_t alir_e16_0 = (int64_t)(intptr_t)((u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])); int64_t alir_e16_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775808")))))), (int64_t)(((((u_k)))))))); int64_t alir_e16_r = (alir_e16_0  != alir_e16_1); alir_e16_r; }))))) {
alir_baris = 765;
(void)(((((u_exact)))) = ((((0LL)))));
}
alir_baris = 767;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 769;
if ((alir_baris = 769, ((((u_exact) == (1LL)))))) {
alir_baris = 770;
(void)(((((u_push_tok(((((1LL)))), ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))), ((((0LL)))), ((((0LL))))))))));
alir_baris = 771;
(void)(({ int64_t *alir_p17 = &(((((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_tcount, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]))))); int64_t alir_v17 = (((((1LL))))); *alir_p17 = alir_v17; (void)0; }));
} else {
alir_baris = 773;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 774;
while ((alir_baris = 774, ((((u_k < 19LL)))))) {
alir_baris = 775;
if ((alir_baris = 775, (((({ int64_t alir_c18_0 = (u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]); int64_t alir_c18_1 = (alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775807")))))), (int64_t)(((((u_k))))))); (alir_c18_0  > alir_c18_1); })))))) {
alir_baris = 776;
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
} else if ((alir_baris = 777, (((({ int64_t alir_c19_0 = (u_src[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]); int64_t alir_c19_1 = (alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"9223372036854775807")))))), (int64_t)(((((u_k))))))); (alir_c19_0  < alir_c19_1); })))))) {
alir_baris = 778;
(void)(((((u_k)))) = ((((19LL)))));
} else {
alir_baris = 780;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}

}
alir_baris = 783;
(void)(((((u_val)))) = ((((0LL)))));
alir_baris = 784;
(void)(((((u_k)))) = ((((u_off)))));
alir_baris = 785;
while ((alir_baris = 785, ((((u_k < alir_addsub(u_off, (int64_t)0, u_len))))))) {
alir_baris = 786;
(void)(((((u_val)))) = ((((alir_addsub(alir_muldivmod(u_val, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))], (int64_t)1, 48LL))))))))))));
alir_baris = 787;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 789;
(void)(((((u_push_tok(((((1LL)))), ((((u_val)))), ((((0LL)))), ((((0LL))))))))));
}
} else {
alir_baris = 792;
if ((alir_baris = 792, ((((u_len > 19LL)))))) {
alir_baris = 793;
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
}
alir_baris = 795;
(void)(((((u_val)))) = ((((0LL)))));
alir_baris = 796;
(void)(((((u_k)))) = ((((u_off)))));
alir_baris = 797;
while ((alir_baris = 797, ((((u_k < alir_addsub(u_off, (int64_t)0, u_len))))))) {
alir_baris = 798;
(void)(((((u_val)))) = ((((alir_addsub(alir_muldivmod(u_val, (int64_t)0, 10LL), (int64_t)0, (((((alir_addsub(u_src[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))], (int64_t)1, 48LL))))))))))));
alir_baris = 799;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 801;
(void)(((((u_push_tok(((((1LL)))), ((((u_val)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 803, ((((u_is_letter(((((u_c))))))))))) {
alir_baris = 804;
(void)(((((u_off)))) = ((((u_text_len)))));
alir_baris = 805;
while ((alir_baris = 805, ((((u_spos < u_src_len)) && (((((((u_is_letter(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))) || (((u_is_digit(((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))])))))))))))))))) {
alir_baris = 806;
if ((alir_baris = 806, ((((u_text_len >= 2097152LL)))))) {
alir_baris = 807;
(void)(((((u_fail(((((((int64_t)(intptr_t)"text buffer full\n")))))))))));
}
alir_baris = 809;
(void)(({ int64_t *alir_p20 = &(((((u_txt[alir_idx((int64_t)(((((u_text_len))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))); int64_t alir_v20 = (((((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))); *alir_p20 = alir_v20; (void)0; }));
alir_baris = 810;
(void)(((((u_text_len)))) = ((((alir_addsub(u_text_len, (int64_t)0, 1LL))))));
alir_baris = 811;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
}
alir_baris = 813;
(void)(((((({ int64_t alir_q21_0 = ((((u_kw_kind(((((u_off)))), ((((alir_addsub(u_text_len, (int64_t)1, u_off)))))))))); int64_t alir_q21_1 = ((((0LL)))); int64_t alir_q21_2 = ((((u_off)))); int64_t alir_q21_3 = ((((alir_addsub(u_text_len, (int64_t)1, u_off))))); u_push_tok(alir_q21_0, alir_q21_1, alir_q21_2, alir_q21_3); }))))));
} else if ((alir_baris = 814, ((((u_c) == (34LL)))))) {
alir_baris = 815;
(void)(((((u_lex_string())))));
} else {
alir_baris = 817;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 818;
if ((alir_baris = 818, ((((u_c) == (43LL)))))) {
alir_baris = 819;
(void)(((((u_push_tok(((((4LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 820, ((((u_c) == (45LL)))))) {
alir_baris = 821;
if ((alir_baris = 821, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (62LL)))))) {
alir_baris = 822;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 823;
(void)(((((u_push_tok(((((28LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 825;
(void)(((((u_push_tok(((((5LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 827, ((((u_c) == (42LL)))))) {
alir_baris = 828;
(void)(((((u_push_tok(((((6LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 829, ((((u_c) == (47LL)))))) {
alir_baris = 830;
(void)(((((u_push_tok(((((7LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 831, ((((u_c) == (37LL)))))) {
alir_baris = 832;
(void)(((((u_push_tok(((((8LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 833, ((((u_c) == (40LL)))))) {
alir_baris = 834;
(void)(((((u_push_tok(((((18LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 835, ((((u_c) == (41LL)))))) {
alir_baris = 836;
(void)(((((u_push_tok(((((19LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 837, ((((u_c) == (123LL)))))) {
alir_baris = 838;
(void)(((((u_push_tok(((((20LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 839, ((((u_c) == (125LL)))))) {
alir_baris = 840;
(void)(((((u_push_tok(((((21LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 841, ((((u_c) == (91LL)))))) {
alir_baris = 842;
(void)(((((u_push_tok(((((22LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 843, ((((u_c) == (93LL)))))) {
alir_baris = 844;
(void)(((((u_push_tok(((((23LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 845, ((((u_c) == (44LL)))))) {
alir_baris = 846;
(void)(((((u_push_tok(((((24LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 847, ((((u_c) == (59LL)))))) {
alir_baris = 848;
(void)(((((u_push_tok(((((25LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 849, ((((u_c) == (58LL)))))) {
alir_baris = 850;
(void)(((((u_push_tok(((((26LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 851, ((((u_c) == (46LL)))))) {
alir_baris = 852;
(void)(((((u_push_tok(((((41LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else if ((alir_baris = 853, ((((u_c) == (61LL)))))) {
alir_baris = 854;
if ((alir_baris = 854, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 855;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 856;
(void)(((((u_push_tok(((((13LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 858;
(void)(((((u_push_tok(((((27LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 860, ((((u_c) == (33LL)))))) {
alir_baris = 861;
if ((alir_baris = 861, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 862;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 863;
(void)(((((u_push_tok(((((14LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 865;
(void)(((((u_push_tok(((((17LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 867, ((((u_c) == (60LL)))))) {
alir_baris = 868;
if ((alir_baris = 868, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 869;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 870;
(void)(((((u_push_tok(((((11LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 872;
(void)(((((u_push_tok(((((9LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 874, ((((u_c) == (62LL)))))) {
alir_baris = 875;
if ((alir_baris = 875, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (61LL)))))) {
alir_baris = 876;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 877;
(void)(((((u_push_tok(((((12LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 879;
(void)(((((u_push_tok(((((10LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
}
} else if ((alir_baris = 881, ((((u_c) == (38LL)))))) {
alir_baris = 882;
if ((alir_baris = 882, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (38LL)))))) {
alir_baris = 883;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 884;
(void)(((((u_push_tok(((((15LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 886;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected &&\n")))))))))));
}
} else if ((alir_baris = 888, ((((u_c) == (124LL)))))) {
alir_baris = 889;
if ((alir_baris = 889, ((((u_spos < u_src_len)) && ((u_src[alir_idx((int64_t)(((((u_spos))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (124LL)))))) {
alir_baris = 890;
(void)(((((u_spos)))) = ((((alir_addsub(u_spos, (int64_t)0, 1LL))))));
alir_baris = 891;
(void)(((((u_push_tok(((((16LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
} else {
alir_baris = 893;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected ||\n")))))))))));
}
} else {
alir_baris = 896;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unexpected character\n")))))))))));
}




















}




}
alir_baris = 900;
(void)(((((u_push_tok(((((0LL)))), ((((0LL)))), ((((0LL)))), ((((0LL))))))))));
alir_baris = 901;
return ((((0LL))));
    return 0;
}

int64_t u_outc(int64_t u_c) {
    (void)u_c;
alir_baris = 905;
int64_t u_idx = 0;
alir_baris = 906;
if ((alir_baris = 906, ((((u_sink) != (0LL)))))) {
alir_baris = 907;
return ((((0LL))));
}
alir_baris = 909;
if ((alir_baris = 909, ((((u_cap_depth > 0LL)))))) {
alir_baris = 910;
(void)(((((u_idx)))) = ((((alir_addsub(u_cap_base[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))], (int64_t)0, u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))]))))));
alir_baris = 911;
if ((alir_baris = 911, ((((u_idx >= alir_addsub(u_cap_base[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))], (int64_t)0, 8192LL))))))) {
alir_baris = 912;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too large\n")))))))))));
}
alir_baris = 914;
(void)(({ int64_t *alir_p22 = &(((((u_cap[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_cap)/sizeof(u_cap[0])))]))))); int64_t alir_v22 = (((((u_c))))); *alir_p22 = alir_v22; (void)0; }));
alir_baris = 915;
(void)(({ int64_t *alir_p23 = &(((((u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))]))))); int64_t alir_v23 = (((((alir_addsub(u_cap_len[alir_idx((int64_t)(((((alir_addsub(u_cap_depth, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))], (int64_t)0, 1LL)))))); *alir_p23 = alir_v23; (void)0; }));
} else if ((alir_baris = 916, ((((u_target) == (0LL)))))) {
alir_baris = 917;
if ((alir_baris = 917, ((((u_pre_len >= 1048576LL)))))) {
alir_baris = 918;
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
alir_baris = 920;
(void)(({ int64_t *alir_p24 = &(((((u_pre[alir_idx((int64_t)(((((u_pre_len))))), (int64_t)(sizeof(u_pre)/sizeof(u_pre[0])))]))))); int64_t alir_v24 = (((((u_c))))); *alir_p24 = alir_v24; (void)0; }));
alir_baris = 921;
(void)(((((u_pre_len)))) = ((((alir_addsub(u_pre_len, (int64_t)0, 1LL))))));
} else {
alir_baris = 923;
if ((alir_baris = 923, ((((u_mb_len >= 1048576LL)))))) {
alir_baris = 924;
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
alir_baris = 926;
(void)(({ int64_t *alir_p25 = &(((((u_mb[alir_idx((int64_t)(((((u_mb_len))))), (int64_t)(sizeof(u_mb)/sizeof(u_mb[0])))]))))); int64_t alir_v25 = (((((u_c))))); *alir_p25 = alir_v25; (void)0; }));
alir_baris = 927;
(void)(((((u_mb_len)))) = ((((alir_addsub(u_mb_len, (int64_t)0, 1LL))))));
}

alir_baris = 929;
return ((((0LL))));
    return 0;
}

int64_t u_cap_push(void) {
alir_baris = 933;
if ((alir_baris = 933, ((((u_cap_depth >= 256LL)))))) {
alir_baris = 934;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
alir_baris = 936;
(void)(({ int64_t *alir_p26 = &(((((u_cap_base[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))]))))); int64_t alir_v26 = (((((u_cap_top))))); *alir_p26 = alir_v26; (void)0; }));
alir_baris = 937;
(void)(({ int64_t *alir_p27 = &(((((u_cap_len[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))]))))); int64_t alir_v27 = (((((0LL))))); *alir_p27 = alir_v27; (void)0; }));
alir_baris = 938;
(void)(((((u_cap_top)))) = ((((alir_addsub(u_cap_top, (int64_t)0, 8192LL))))));
alir_baris = 939;
if ((alir_baris = 939, ((((u_cap_top > 2097152LL)))))) {
alir_baris = 940;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too large\n")))))))))));
}
alir_baris = 942;
(void)(((((u_cap_depth)))) = ((((alir_addsub(u_cap_depth, (int64_t)0, 1LL))))));
alir_baris = 943;
return ((((0LL))));
    return 0;
}

int64_t u_cap_pop(void) {
alir_baris = 947;
(void)(((((u_cap_depth)))) = ((((alir_addsub(u_cap_depth, (int64_t)1, 1LL))))));
alir_baris = 948;
(void)(((((u_cap_last_base)))) = ((((u_cap_base[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_base)/sizeof(u_cap_base[0])))])))));
alir_baris = 949;
(void)(((((u_cap_last_len)))) = ((((u_cap_len[alir_idx((int64_t)(((((u_cap_depth))))), (int64_t)(sizeof(u_cap_len)/sizeof(u_cap_len[0])))])))));
alir_baris = 950;
return ((((0LL))));
    return 0;
}

int64_t u_cap_emit(int64_t u_base, int64_t u_length) {
    (void)u_base;
    (void)u_length;
alir_baris = 954;
int64_t u_k = 0;
alir_baris = 955;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 956;
while ((alir_baris = 956, ((((u_k < u_length)))))) {
alir_baris = 957;
(void)(((((u_outc(((((u_cap[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_cap)/sizeof(u_cap[0])))]))))))))));
alir_baris = 958;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 960;
return ((((0LL))));
    return 0;
}

int64_t u_oadd(int64_t u_c) {
    (void)u_c;
alir_baris = 964;
if ((alir_baris = 964, ((((u_out_len >= 2097152LL)))))) {
alir_baris = 965;
(void)(((((u_fail(((((((int64_t)(intptr_t)"generated program too large\n")))))))))));
}
alir_baris = 967;
(void)(({ int64_t *alir_p28 = &(((((u_out[alir_idx((int64_t)(((((u_out_len))))), (int64_t)(sizeof(u_out)/sizeof(u_out[0])))]))))); int64_t alir_v28 = (((((u_c))))); *alir_p28 = alir_v28; (void)0; }));
alir_baris = 968;
(void)(((((u_out_len)))) = ((((alir_addsub(u_out_len, (int64_t)0, 1LL))))));
alir_baris = 969;
return ((((0LL))));
    return 0;
}

int64_t u_outs(int64_t u_s) {
    (void)u_s;
alir_baris = 973;
int64_t u_k = 0;
alir_baris = 974;
int64_t u_len = 0;
alir_baris = 975;
int64_t u_c = 0;
alir_baris = 976;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 977;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 978;
while ((alir_baris = 978, ((((u_k < u_len)))))) {
alir_baris = 979;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
alir_baris = 980;
(void)(((((u_outc(((((u_c))))))))));
alir_baris = 981;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 983;
return ((((0LL))));
    return 0;
}

int64_t u_oadds(int64_t u_s) {
    (void)u_s;
alir_baris = 987;
int64_t u_k = 0;
alir_baris = 988;
int64_t u_len = 0;
alir_baris = 989;
int64_t u_c = 0;
alir_baris = 990;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 991;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 992;
while ((alir_baris = 992, ((((u_k < u_len)))))) {
alir_baris = 993;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
alir_baris = 994;
(void)(((((u_oadd(((((u_c))))))))));
alir_baris = 995;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 997;
return ((((0LL))));
    return 0;
}

int64_t u_outn(int64_t u_value) {
    (void)u_value;
alir_baris = 1001;
int64_t u_d[32LL] = {0};
alir_baris = 1002;
int64_t u_cnt = 0;
alir_baris = 1003;
int64_t u_neg = 0;
alir_baris = 1004;
if ((alir_baris = 1004, ((((u_value) == (alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))))) {
alir_baris = 1005;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(-9223372036854775807LL - 1LL)")))))))))));
alir_baris = 1006;
return ((((0LL))));
}
alir_baris = 1008;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 1009;
if ((alir_baris = 1009, ((((u_value < 0LL)))))) {
alir_baris = 1010;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 1011;
(void)(((((u_value)))) = ((((alir_addsub(0LL, (int64_t)1, u_value))))));
}
alir_baris = 1013;
(void)(((((u_cnt)))) = ((((0LL)))));
alir_baris = 1014;
if ((alir_baris = 1014, ((((u_value) == (0LL)))))) {
alir_baris = 1015;
(void)(({ int64_t *alir_p29 = &(((((u_d[0]))))); int64_t alir_v29 = (((((48LL))))); *alir_p29 = alir_v29; (void)0; }));
alir_baris = 1016;
(void)(((((u_cnt)))) = ((((1LL)))));
}
alir_baris = 1018;
while ((alir_baris = 1018, ((((u_value > 0LL)))))) {
alir_baris = 1019;
(void)(({ int64_t *alir_p30 = &(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))); int64_t alir_v30 = (((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL)))))))))))); *alir_p30 = alir_v30; (void)0; }));
alir_baris = 1020;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
alir_baris = 1021;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 1023;
if ((alir_baris = 1023, ((((u_neg) == (1LL)))))) {
alir_baris = 1024;
(void)(((((u_outc(((((45LL))))))))));
}
alir_baris = 1026;
while ((alir_baris = 1026, ((((u_cnt > 0LL)))))) {
alir_baris = 1027;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
alir_baris = 1028;
(void)(((((u_outc(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
alir_baris = 1030;
(void)(((((u_outs(((((((int64_t)(intptr_t)"LL")))))))))));
alir_baris = 1031;
return ((((0LL))));
    return 0;
}

int64_t u_outnum(int64_t u_value) {
    (void)u_value;
alir_baris = 1035;
int64_t u_d[32LL] = {0};
alir_baris = 1036;
int64_t u_cnt = 0;
alir_baris = 1037;
(void)(((((u_cnt)))) = ((((0LL)))));
alir_baris = 1038;
if ((alir_baris = 1038, ((((u_value) == (0LL)))))) {
alir_baris = 1039;
(void)(((((u_outc(((((48LL))))))))));
alir_baris = 1040;
return ((((0LL))));
}
alir_baris = 1042;
while ((alir_baris = 1042, ((((u_value > 0LL)))))) {
alir_baris = 1043;
(void)(({ int64_t *alir_p31 = &(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))); int64_t alir_v31 = (((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL)))))))))))); *alir_p31 = alir_v31; (void)0; }));
alir_baris = 1044;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
alir_baris = 1045;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 1047;
while ((alir_baris = 1047, ((((u_cnt > 0LL)))))) {
alir_baris = 1048;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
alir_baris = 1049;
(void)(((((u_outc(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
alir_baris = 1051;
return ((((0LL))));
    return 0;
}

int64_t u_span_has_call(int64_t u_start, int64_t u_end) {
    (void)u_start;
    (void)u_end;
alir_baris = 1058;
int64_t u_k = 0;
alir_baris = 1059;
(void)(((((u_k)))) = ((((u_start)))));
alir_baris = 1060;
while ((alir_baris = 1060, ((((alir_addsub(u_k, (int64_t)0, 1LL) < u_end)))))) {
alir_baris = 1061;
if ((alir_baris = 1061, ((((u_tkind[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_k, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 1062;
return ((((1LL))));
}
alir_baris = 1064;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1066;
return ((((0LL))));
    return 0;
}

int64_t u_expr_has_call_here(void) {
alir_baris = 1073;
int64_t u_p = 0;
alir_baris = 1074;
int64_t u_depth = 0;
alir_baris = 1075;
int64_t u_done = 0;
alir_baris = 1076;
int64_t u_k = 0;
alir_baris = 1077;
(void)(((((u_p)))) = ((((u_tpos)))));
alir_baris = 1078;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 1079;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 1080;
while ((alir_baris = 1080, ((((u_done) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 1081;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 1082;
if ((alir_baris = 1082, ((((u_k) == (18LL))) || (((u_k) == (22LL)))))) {
alir_baris = 1083;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if ((alir_baris = 1084, ((((u_k) == (19LL))) || (((u_k) == (23LL)))))) {
alir_baris = 1085;
if ((alir_baris = 1085, ((((u_depth > 0LL)))))) {
alir_baris = 1086;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
} else {
alir_baris = 1088;
(void)(((((u_done)))) = ((((1LL)))));
}
} else if ((alir_baris = 1090, ((((u_depth) == (0LL)) && (((((((u_k) == (15LL))) || (((u_k) == (16LL))) || (((u_k) == (20LL))) || (((u_k) == (21LL))) || (((u_k) == (24LL))) || (((u_k) == (25LL))) || (((u_k) == (26LL))) || (((u_k) == (27LL))) || (((u_k) == (28LL))) || ((((((((u_k >= 29LL)) && ((u_k) != (38LL)) && ((u_k) != (39LL)) && ((u_k) != (41LL)))))))))))))))) {
alir_baris = 1091;
(void)(((((u_done)))) = ((((1LL)))));
}


alir_baris = 1093;
if ((alir_baris = 1093, ((((u_done) == (0LL)) && ((u_k) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 1094;
return ((((1LL))));
}
alir_baris = 1096;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 1098;
return ((((0LL))));
    return 0;
}

int64_t u_emit_seq_var(int64_t u_id, int64_t u_idx) {
    (void)u_id;
    (void)u_idx;
alir_baris = 1102;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_s")))))))))));
alir_baris = 1103;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 1104;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 1105;
(void)(((((u_outnum(((((u_idx))))))))));
alir_baris = 1106;
return ((((0LL))));
    return 0;
}

int64_t u_emit_arith_seq(int64_t u_level, int64_t u_count, int64_t u_mul) {
    (void)u_level;
    (void)u_count;
    (void)u_mul;
alir_baris = 1112;
int64_t u_k = 0;
alir_baris = 1113;
int64_t u_id = 0;
alir_baris = 1114;
int64_t u_op = 0;
alir_baris = 1115;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 1116;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 1117;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t ")))))))))));
alir_baris = 1118;
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
alir_baris = 1119;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (")))))))))));
alir_baris = 1120;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 1121;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 1122;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1123;
while ((alir_baris = 1123, ((((u_k < u_count)))))) {
alir_baris = 1124;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t ")))))))))));
alir_baris = 1125;
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
alir_baris = 1126;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (")))))))))));
alir_baris = 1127;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 1128;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 1129;
if ((alir_baris = 1129, ((((u_k) == (0LL)))))) {
alir_baris = 1130;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_r")))))))))));
alir_baris = 1131;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 1132;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
} else {
alir_baris = 1134;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1135;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 1136;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
}
alir_baris = 1138;
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
alir_baris = 1139;
if ((alir_baris = 1139, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 1140;
if ((alir_baris = 1140, ((((u_mul) == (1LL)))))) {
alir_baris = 1141;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_muldivmod(")))))))))));
} else {
alir_baris = 1143;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_addsub(")))))))))));
}
alir_baris = 1145;
if ((alir_baris = 1145, ((((u_k) == (0LL)))))) {
alir_baris = 1146;
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
} else {
alir_baris = 1148;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1149;
(void)(((((u_outnum(((((u_id))))))))));
}
alir_baris = 1151;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
alir_baris = 1152;
(void)(((((u_outnum(((((u_op))))))))));
alir_baris = 1153;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 1154;
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
alir_baris = 1155;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
} else {
alir_baris = 1157;
if ((alir_baris = 1157, ((((u_k) == (0LL)))))) {
alir_baris = 1158;
(void)(((((u_emit_seq_var(((((u_id)))), ((((0LL))))))))));
} else {
alir_baris = 1160;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1161;
(void)(((((u_outnum(((((u_id))))))))));
}
alir_baris = 1163;
if ((alir_baris = 1163, ((((u_mul) == (1LL)))))) {
alir_baris = 1164;
if ((alir_baris = 1164, ((((u_op) == (0LL)))))) {
alir_baris = 1165;
(void)(((((u_outs(((((((int64_t)(intptr_t)" * ")))))))))));
} else if ((alir_baris = 1166, ((((u_op) == (1LL)))))) {
alir_baris = 1167;
(void)(((((u_outs(((((((int64_t)(intptr_t)" / ")))))))))));
} else {
alir_baris = 1169;
(void)(((((u_outs(((((((int64_t)(intptr_t)" % ")))))))))));
}

} else {
alir_baris = 1172;
if ((alir_baris = 1172, ((((u_op) == (0LL)))))) {
alir_baris = 1173;
(void)(((((u_outs(((((((int64_t)(intptr_t)" + ")))))))))));
} else {
alir_baris = 1175;
(void)(((((u_outs(((((((int64_t)(intptr_t)" - ")))))))))));
}
}
alir_baris = 1178;
(void)(((((u_emit_seq_var(((((u_id)))), ((((alir_addsub(u_k, (int64_t)0, 1LL)))))))))));
alir_baris = 1179;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; ")))))))))));
}
alir_baris = 1181;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1183;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_r")))))))))));
alir_baris = 1184;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 1185;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
alir_baris = 1186;
return ((((0LL))));
    return 0;
}

int64_t u_outtok(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1190;
int64_t u_k = 0;
alir_baris = 1191;
(void)(((((u_outc(((((117LL))))))))));
alir_baris = 1192;
(void)(((((u_outc(((((95LL))))))))));
alir_baris = 1193;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1194;
while ((alir_baris = 1194, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1195;
(void)(((((u_outc(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 1196;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1198;
return ((((0LL))));
    return 0;
}

int64_t u_outraw(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1202;
int64_t u_k = 0;
alir_baris = 1203;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1204;
while ((alir_baris = 1204, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1205;
(void)(((((u_outc(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 1206;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1208;
return ((((0LL))));
    return 0;
}

int64_t u_emit_string_at(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1212;
int64_t u_k = 0;
alir_baris = 1213;
int64_t u_c = 0;
alir_baris = 1214;
(void)(((((u_outs(((((((int64_t)(intptr_t)"((int64_t)(intptr_t)\"")))))))))));
alir_baris = 1215;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1216;
while ((alir_baris = 1216, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1217;
(void)(((((u_c)))) = ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))));
alir_baris = 1218;
if ((alir_baris = 1218, ((((u_c) == (34LL)))))) {
alir_baris = 1219;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\\"")))))))))));
} else if ((alir_baris = 1220, ((((u_c) == (92LL)))))) {
alir_baris = 1221;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\\\")))))))))));
} else if ((alir_baris = 1222, ((((u_c) == (10LL)))))) {
alir_baris = 1223;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\n")))))))))));
} else if ((alir_baris = 1224, ((((u_c) == (13LL)))))) {
alir_baris = 1225;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\r")))))))))));
} else if ((alir_baris = 1226, ((((u_c) == (9LL)))))) {
alir_baris = 1227;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\t")))))))))));
} else if ((alir_baris = 1228, ((((u_c) == (63LL)))))) {
alir_baris = 1229;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\\\?")))))))))));
} else {
alir_baris = 1231;
(void)(((((u_outc(((((u_c))))))))));
}





alir_baris = 1233;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1235;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\")")))))))))));
alir_baris = 1236;
return ((((0LL))));
    return 0;
}

int64_t u_is_name(int64_t u_idx, int64_t u_literal) {
    (void)u_idx;
    (void)u_literal;
alir_baris = 1240;
int64_t u_k = 0;
alir_baris = 1241;
int64_t u_c = 0;
alir_baris = 1242;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1243;
if ((alir_baris = 1243, ((({ int64_t alir_e32_0 = (int64_t)(intptr_t)((alir_teks_panjang((const char *)(intptr_t)(((((u_literal)))))))); int64_t alir_e32_1 = (int64_t)(intptr_t)((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])); int64_t alir_e32_r = (alir_e32_0  != alir_e32_1); alir_e32_r; }))))) {
alir_baris = 1244;
return ((((0LL))));
}
alir_baris = 1246;
while ((alir_baris = 1246, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1247;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_literal))))), (int64_t)(((((u_k)))))))))));
alir_baris = 1248;
if ((alir_baris = 1248, ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_c)))))) {
alir_baris = 1249;
return ((((0LL))));
}
alir_baris = 1251;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1253;
return ((((1LL))));
    return 0;
}

int64_t u_token_text_equal(int64_t u_a, int64_t u_b) {
    (void)u_a;
    (void)u_b;
alir_baris = 1257;
int64_t u_k = 0;
alir_baris = 1258;
if ((alir_baris = 1258, ((((u_tlen[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]) != (u_tlen[alir_idx((int64_t)(((((u_b))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1259;
return ((((0LL))));
}
alir_baris = 1261;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1262;
while ((alir_baris = 1262, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 1263;
if ((alir_baris = 1263, ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_a))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]) != (u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_b))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))))) {
alir_baris = 1264;
return ((((0LL))));
}
alir_baris = 1266;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1268;
return ((((1LL))));
    return 0;
}

int64_t u_array_size_of(int64_t u_name_idx) {
    (void)u_name_idx;
alir_baris = 1272;
int64_t u_k = 0;
alir_baris = 1273;
int64_t u_found = 0;
alir_baris = 1274;
int64_t u_size = 0;
alir_baris = 1275;
(void)(((((u_found)))) = ((((0LL)))));
alir_baris = 1276;
(void)(((((u_size)))) = ((((0LL)))));
alir_baris = 1277;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1278;
while ((alir_baris = 1278, ((((u_k < u_arr_count)))))) {
alir_baris = 1279;
if ((alir_baris = 1279, ((((u_token_text_equal(((((u_arr_idx[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))])))), ((((u_name_idx))))))))))) {
alir_baris = 1280;
if ((alir_baris = 1280, ((((u_found) == (0LL)))))) {
alir_baris = 1281;
(void)(((((u_found)))) = ((((1LL)))));
alir_baris = 1282;
(void)(((((u_size)))) = ((((u_arr_size[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))])))));
} else if ((alir_baris = 1283, ((((u_arr_size[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))]) != (u_size)))))) {
alir_baris = 1284;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}

}
alir_baris = 1287;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1289;
if ((alir_baris = 1289, ((((u_found) == (0LL)))))) {
alir_baris = 1290;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 1292;
return ((((u_size))));
    return 0;
}

int64_t u_struct_slot(int64_t u_name_idx) {
    (void)u_name_idx;
alir_baris = 1297;
int64_t u_k = 0;
alir_baris = 1298;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1299;
while ((alir_baris = 1299, ((((u_k < u_st_count)))))) {
alir_baris = 1300;
if ((alir_baris = 1300, ((((u_token_text_equal(((((u_st_name[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))])))), ((((u_name_idx))))))))))) {
alir_baris = 1301;
return ((((u_k))));
}
alir_baris = 1303;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1305;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_struct_field_slot(int64_t u_sid, int64_t u_field_idx) {
    (void)u_sid;
    (void)u_field_idx;
alir_baris = 1309;
int64_t u_k = 0;
alir_baris = 1310;
int64_t u_base = 0;
alir_baris = 1311;
(void)(((((u_base)))) = ((((alir_muldivmod(u_sid, (int64_t)0, 32LL))))));
alir_baris = 1312;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1313;
while ((alir_baris = 1313, ((((u_k < u_st_field_n[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))))) {
alir_baris = 1314;
if ((alir_baris = 1314, ((((u_token_text_equal(((((u_st_field_tok[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))])))), ((((u_field_idx))))))))))) {
alir_baris = 1315;
return ((((alir_addsub(u_base, (int64_t)0, u_k)))));
}
alir_baris = 1317;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1319;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_enum_slot(int64_t u_name_idx) {
    (void)u_name_idx;
alir_baris = 1323;
int64_t u_k = 0;
alir_baris = 1324;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1325;
while ((alir_baris = 1325, ((((u_k < u_en_count)))))) {
alir_baris = 1326;
if ((alir_baris = 1326, ((((u_token_text_equal(((((u_en_name[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_en_name)/sizeof(u_en_name[0])))])))), ((((u_name_idx))))))))))) {
alir_baris = 1327;
return ((((u_k))));
}
alir_baris = 1329;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1331;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_enum_variant_slot(int64_t u_eid, int64_t u_tok_idx) {
    (void)u_eid;
    (void)u_tok_idx;
alir_baris = 1335;
int64_t u_k = 0;
alir_baris = 1336;
int64_t u_base = 0;
alir_baris = 1337;
(void)(((((u_base)))) = ((((alir_muldivmod(u_eid, (int64_t)0, 32LL))))));
alir_baris = 1338;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1339;
while ((alir_baris = 1339, ((((u_k < u_en_var_n[alir_idx((int64_t)(((((u_eid))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))))) {
alir_baris = 1340;
if ((alir_baris = 1340, ((((u_token_text_equal(((((u_en_var_tok[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_k)))))), (int64_t)(sizeof(u_en_var_tok)/sizeof(u_en_var_tok[0])))])))), ((((u_tok_idx))))))))))) {
alir_baris = 1341;
return ((((alir_addsub(u_base, (int64_t)0, u_k)))));
}
alir_baris = 1343;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1345;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_variant_enum(int64_t u_tok_idx) {
    (void)u_tok_idx;
alir_baris = 1349;
int64_t u_e = 0;
alir_baris = 1350;
(void)(((((u_e)))) = ((((0LL)))));
alir_baris = 1351;
while ((alir_baris = 1351, ((((u_e < u_en_count)))))) {
alir_baris = 1352;
if ((alir_baris = 1352, (((({ int64_t alir_c33_0 = (u_enum_variant_slot(((((u_e)))), ((((u_tok_idx)))))); int64_t alir_c33_1 = (0LL); (alir_c33_0  >= alir_c33_1); })))))) {
alir_baris = 1353;
return ((((u_e))));
}
alir_baris = 1355;
(void)(((((u_e)))) = ((((alir_addsub(u_e, (int64_t)0, 1LL))))));
}
alir_baris = 1357;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_is_array_type(int64_t u_ty) {
    (void)u_ty;
alir_baris = 1361;
if ((alir_baris = 1361, ((((u_ty) == (3LL))) || ((((((((u_ty >= 300LL)) && ((u_ty < 400LL))))))))))) {
alir_baris = 1362;
return ((((1LL))));
}
alir_baris = 1364;
return ((((0LL))));
    return 0;
}

int64_t u_array_element_type(int64_t u_ty) {
    (void)u_ty;
alir_baris = 1368;
if ((alir_baris = 1368, ((((u_ty) == (3LL)))))) {
alir_baris = 1369;
return ((((1LL))));
}
alir_baris = 1371;
return (((((((((alir_addsub(u_ty, (int64_t)1, 200LL))))))))));
    return 0;
}

int64_t u_emit_c_type(int64_t u_ty) {
    (void)u_ty;
alir_baris = 1375;
if ((alir_baris = 1375, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 1376;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_st_")))))))))));
alir_baris = 1377;
(void)(((((u_outraw(((((u_st_name[alir_idx((int64_t)(((((alir_addsub(u_ty, (int64_t)1, 100LL)))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))]))))))))));
} else if ((alir_baris = 1378, ((((u_ty >= 300LL)) && ((u_ty < 400LL)))))) {
alir_baris = 1379;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_st_")))))))))));
alir_baris = 1380;
(void)(((((u_outraw(((((u_st_name[alir_idx((int64_t)(((((alir_addsub(u_ty, (int64_t)1, 300LL)))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))]))))))))));
} else if ((alir_baris = 1381, ((((u_ty) == (5LL))) || (((u_ty) == (6LL)))))) {
alir_baris = 1382;
(void)(((((u_outs(((((((int64_t)(intptr_t)"void *")))))))))));
} else {
alir_baris = 1384;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t")))))))))));
}


alir_baris = 1386;
return ((((0LL))));
    return 0;
}

int64_t u_parse_type(void) {
alir_baris = 1390;
int64_t u_sid = 0;
alir_baris = 1391;
if ((alir_baris = 1391, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (31LL)))))) {
alir_baris = 1392;
(void)(((((u_advance())))));
alir_baris = 1393;
return ((((1LL))));
}
alir_baris = 1395;
if ((alir_baris = 1395, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (45LL)))))) {
alir_baris = 1396;
(void)(((((u_advance())))));
alir_baris = 1397;
return ((((5LL))));
}
alir_baris = 1399;
if ((alir_baris = 1399, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (36LL)))))) {
alir_baris = 1400;
(void)(((((u_advance())))));
alir_baris = 1401;
return ((((2LL))));
}
alir_baris = 1403;
if ((alir_baris = 1403, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (37LL)))))) {
alir_baris = 1404;
(void)(((((u_advance())))));
alir_baris = 1405;
return ((((4LL))));
}
alir_baris = 1407;
if ((alir_baris = 1407, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ({ int64_t alir_e34_0 = (int64_t)(intptr_t)((u_is_name(((((u_tpos)))), ((((((int64_t)(intptr_t)"daftar_int")))))))); int64_t alir_e34_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e34_r = (alir_e34_0  == alir_e34_1); alir_e34_r; }))))) {
alir_baris = 1408;
(void)(((((u_advance())))));
alir_baris = 1409;
return ((((6LL))));
}
alir_baris = 1411;
if ((alir_baris = 1411, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)))))) {
alir_baris = 1412;
(void)(((((u_sid)))) = ((((u_struct_slot(((((u_tpos))))))))));
alir_baris = 1413;
if ((alir_baris = 1413, ((((u_sid >= 0LL)))))) {
alir_baris = 1414;
if ((alir_baris = 1414, ((((u_st_pos[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_pos)/sizeof(u_st_pos[0])))] >= u_tpos)))))) {
alir_baris = 1415;
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct used before its declaration\n")))))))))));
}
alir_baris = 1417;
(void)(((((u_advance())))));
alir_baris = 1418;
return ((((alir_addsub(100LL, (int64_t)0, u_sid)))));
}
alir_baris = 1420;
(void)(((((u_sid)))) = ((((u_enum_slot(((((u_tpos))))))))));
alir_baris = 1421;
if ((alir_baris = 1421, ((((u_sid >= 0LL)))))) {
alir_baris = 1422;
if ((alir_baris = 1422, ((((u_en_pos[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_en_pos)/sizeof(u_en_pos[0])))] >= u_tpos)))))) {
alir_baris = 1423;
(void)(((((u_fail(((((((int64_t)(intptr_t)"enum used before its declaration\n")))))))))));
}
alir_baris = 1425;
(void)(((((u_advance())))));
alir_baris = 1426;
return ((((alir_addsub(200LL, (int64_t)0, u_sid)))));
}
alir_baris = 1428;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown type\n")))))))))));
}
alir_baris = 1430;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected type int, teks, bool, struktur, or enum\n")))))))))));
alir_baris = 1431;
return ((((1LL))));
    return 0;
}

int64_t u_lookup_sym(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1435;
int64_t u_k = 0;
alir_baris = 1436;
if ((alir_baris = 1436, ((((u_scope_depth) == (0LL)) && (({ int64_t alir_c35_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c35_1 = (0LL); (alir_c35_0  >= alir_c35_1); })))))) {
alir_baris = 1437;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
alir_baris = 1439;
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
alir_baris = 1440;
while ((alir_baris = 1440, ((((u_k >= 0LL)))))) {
alir_baris = 1441;
if ((alir_baris = 1441, ((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1442;
return ((((u_sym_ty[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_ty)/sizeof(u_sym_ty[0])))]))));
}
alir_baris = 1444;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 1446;
return ((((0LL))));
    return 0;
}

int64_t u_is_builtin_name(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1453;
if ((alir_baris = 1453, ((({ int64_t alir_e36_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak")))))))); int64_t alir_e36_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e36_r = (alir_e36_0  == alir_e36_1); alir_e36_r; })) || (({ int64_t alir_e37_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak_teks")))))))); int64_t alir_e37_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e37_r = (alir_e37_0  == alir_e37_1); alir_e37_r; })) || (({ int64_t alir_e38_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_teks")))))))); int64_t alir_e38_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e38_r = (alir_e38_0  == alir_e38_1); alir_e38_r; }))))) {
alir_baris = 1454;
return ((((1LL))));
}
alir_baris = 1456;
if ((alir_baris = 1456, ((({ int64_t alir_e39_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat")))))))); int64_t alir_e39_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e39_r = (alir_e39_0  == alir_e39_1); alir_e39_r; })) || (({ int64_t alir_e40_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat_int")))))))); int64_t alir_e40_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e40_r = (alir_e40_0  == alir_e40_1); alir_e40_r; })) || (({ int64_t alir_e41_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_byte")))))))); int64_t alir_e41_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e41_r = (alir_e41_0  == alir_e41_1); alir_e41_r; }))))) {
alir_baris = 1457;
return ((((1LL))));
}
alir_baris = 1459;
if ((alir_baris = 1459, ((({ int64_t alir_e42_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_arr")))))))); int64_t alir_e42_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e42_r = (alir_e42_0  == alir_e42_1); alir_e42_r; })) || (({ int64_t alir_e43_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"panjang")))))))); int64_t alir_e43_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e43_r = (alir_e43_0  == alir_e43_1); alir_e43_r; })) || (({ int64_t alir_e44_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"byte_teks")))))))); int64_t alir_e44_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e44_r = (alir_e44_0  == alir_e44_1); alir_e44_r; }))))) {
alir_baris = 1460;
return ((((1LL))));
}
alir_baris = 1462;
if ((alir_baris = 1462, ((({ int64_t alir_e45_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_eq")))))))); int64_t alir_e45_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e45_r = (alir_e45_0  == alir_e45_1); alir_e45_r; })) || (({ int64_t alir_e46_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"baca_file")))))))); int64_t alir_e46_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e46_r = (alir_e46_0  == alir_e46_1); alir_e46_r; })) || (({ int64_t alir_e47_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"arg")))))))); int64_t alir_e47_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e47_r = (alir_e47_0  == alir_e47_1); alir_e47_r; }))))) {
alir_baris = 1463;
return ((((1LL))));
}
alir_baris = 1465;
if ((alir_baris = 1465, ((({ int64_t alir_e48_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"argc")))))))); int64_t alir_e48_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e48_r = (alir_e48_0  == alir_e48_1); alir_e48_r; })) || (({ int64_t alir_e49_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"keluar")))))))); int64_t alir_e49_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e49_r = (alir_e49_0  == alir_e49_1); alir_e49_r; }))))) {
alir_baris = 1466;
return ((((1LL))));
}
alir_baris = 1468;
if ((alir_baris = 1468, ((({ int64_t alir_e50_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alokasi_teks")))))))); int64_t alir_e50_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e50_r = (alir_e50_0  == alir_e50_1); alir_e50_r; })) || (({ int64_t alir_e51_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_salin")))))))); int64_t alir_e51_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e51_r = (alir_e51_0  == alir_e51_1); alir_e51_r; }))))) {
alir_baris = 1469;
return ((((1LL))));
}
alir_baris = 1471;
if ((alir_baris = 1471, ((({ int64_t alir_e52_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_gabung")))))))); int64_t alir_e52_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e52_r = (alir_e52_0  == alir_e52_1); alir_e52_r; })) || (({ int64_t alir_e53_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas_teks")))))))); int64_t alir_e53_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e53_r = (alir_e53_0  == alir_e53_1); alir_e53_r; }))))) {
alir_baris = 1472;
return ((((1LL))));
}
alir_baris = 1474;
if ((alir_baris = 1474, ((({ int64_t alir_e54_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_dari_arr")))))))); int64_t alir_e54_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e54_r = (alir_e54_0  == alir_e54_1); alir_e54_r; }))))) {
alir_baris = 1475;
return ((((1LL))));
}
alir_baris = 1477;
if ((alir_baris = 1477, ((({ int64_t alir_e55_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alok")))))))); int64_t alir_e55_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e55_r = (alir_e55_0  == alir_e55_1); alir_e55_r; })) || (({ int64_t alir_e56_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas")))))))); int64_t alir_e56_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e56_r = (alir_e56_0  == alir_e56_1); alir_e56_r; }))))) {
alir_baris = 1478;
return ((((1LL))));
}
alir_baris = 1480;
if ((alir_baris = 1480, ((({ int64_t alir_e57_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_set")))))))); int64_t alir_e57_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e57_r = (alir_e57_0  == alir_e57_1); alir_e57_r; })) || (({ int64_t alir_e58_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_byte")))))))); int64_t alir_e58_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e58_r = (alir_e58_0  == alir_e58_1); alir_e58_r; }))))) {
alir_baris = 1481;
return ((((1LL))));
}
alir_baris = 1483;
if ((alir_baris = 1483, ((({ int64_t alir_e59_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_baru")))))))); int64_t alir_e59_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e59_r = (alir_e59_0  == alir_e59_1); alir_e59_r; })) || (({ int64_t alir_e60_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_dorong")))))))); int64_t alir_e60_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e60_r = (alir_e60_0  == alir_e60_1); alir_e60_r; })) || (({ int64_t alir_e61_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ambil")))))))); int64_t alir_e61_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e61_r = (alir_e61_0  == alir_e61_1); alir_e61_r; }))))) {
alir_baris = 1484;
return ((((1LL))));
}
alir_baris = 1486;
if ((alir_baris = 1486, ((({ int64_t alir_e62_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ubah")))))))); int64_t alir_e62_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e62_r = (alir_e62_0  == alir_e62_1); alir_e62_r; })) || (({ int64_t alir_e63_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_panjang")))))))); int64_t alir_e63_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e63_r = (alir_e63_0  == alir_e63_1); alir_e63_r; })) || (({ int64_t alir_e64_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_bebas")))))))); int64_t alir_e64_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e64_r = (alir_e64_0  == alir_e64_1); alir_e64_r; }))))) {
alir_baris = 1487;
return ((((1LL))));
}
alir_baris = 1489;
return ((((0LL))));
    return 0;
}

int64_t u_is_c_reserved_name(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1493;
int64_t u_k = 0;
alir_baris = 1494;
if ((alir_baris = 1494, ((((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))] >= 5LL)))))) {
alir_baris = 1495;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1496;
while ((alir_baris = 1496, ((((u_k < 5LL)) && ({ int64_t alir_e65_0 = (int64_t)(intptr_t)((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])); int64_t alir_e65_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((((int64_t)(intptr_t)"alir_")))))), (int64_t)(((((u_k)))))))); int64_t alir_e65_r = (alir_e65_0  == alir_e65_1); alir_e65_r; }))))) {
alir_baris = 1497;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1499;
if ((alir_baris = 1499, ((((u_k) == (5LL)))))) {
alir_baris = 1500;
return ((((1LL))));
}
}
alir_baris = 1503;
if ((alir_baris = 1503, ((({ int64_t alir_e66_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"auto")))))))); int64_t alir_e66_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e66_r = (alir_e66_0  == alir_e66_1); alir_e66_r; })) || (({ int64_t alir_e67_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"break")))))))); int64_t alir_e67_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e67_r = (alir_e67_0  == alir_e67_1); alir_e67_r; })) || (({ int64_t alir_e68_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"case")))))))); int64_t alir_e68_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e68_r = (alir_e68_0  == alir_e68_1); alir_e68_r; }))))) {
alir_baris = 1504;
return ((((1LL))));
}
alir_baris = 1506;
if ((alir_baris = 1506, ((({ int64_t alir_e69_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"char")))))))); int64_t alir_e69_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e69_r = (alir_e69_0  == alir_e69_1); alir_e69_r; })) || (({ int64_t alir_e70_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"const")))))))); int64_t alir_e70_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e70_r = (alir_e70_0  == alir_e70_1); alir_e70_r; })) || (({ int64_t alir_e71_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"continue")))))))); int64_t alir_e71_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e71_r = (alir_e71_0  == alir_e71_1); alir_e71_r; }))))) {
alir_baris = 1507;
return ((((1LL))));
}
alir_baris = 1509;
if ((alir_baris = 1509, ((({ int64_t alir_e72_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"default")))))))); int64_t alir_e72_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e72_r = (alir_e72_0  == alir_e72_1); alir_e72_r; })) || (({ int64_t alir_e73_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"do")))))))); int64_t alir_e73_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e73_r = (alir_e73_0  == alir_e73_1); alir_e73_r; })) || (({ int64_t alir_e74_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"double")))))))); int64_t alir_e74_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e74_r = (alir_e74_0  == alir_e74_1); alir_e74_r; }))))) {
alir_baris = 1510;
return ((((1LL))));
}
alir_baris = 1512;
if ((alir_baris = 1512, ((({ int64_t alir_e75_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"else")))))))); int64_t alir_e75_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e75_r = (alir_e75_0  == alir_e75_1); alir_e75_r; })) || (({ int64_t alir_e76_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"enum")))))))); int64_t alir_e76_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e76_r = (alir_e76_0  == alir_e76_1); alir_e76_r; })) || (({ int64_t alir_e77_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"extern")))))))); int64_t alir_e77_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e77_r = (alir_e77_0  == alir_e77_1); alir_e77_r; }))))) {
alir_baris = 1513;
return ((((1LL))));
}
alir_baris = 1515;
if ((alir_baris = 1515, ((({ int64_t alir_e78_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"float")))))))); int64_t alir_e78_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e78_r = (alir_e78_0  == alir_e78_1); alir_e78_r; })) || (({ int64_t alir_e79_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"for")))))))); int64_t alir_e79_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e79_r = (alir_e79_0  == alir_e79_1); alir_e79_r; })) || (({ int64_t alir_e80_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"goto")))))))); int64_t alir_e80_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e80_r = (alir_e80_0  == alir_e80_1); alir_e80_r; }))))) {
alir_baris = 1516;
return ((((1LL))));
}
alir_baris = 1518;
if ((alir_baris = 1518, ((({ int64_t alir_e81_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"if")))))))); int64_t alir_e81_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e81_r = (alir_e81_0  == alir_e81_1); alir_e81_r; })) || (({ int64_t alir_e82_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"inline")))))))); int64_t alir_e82_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e82_r = (alir_e82_0  == alir_e82_1); alir_e82_r; })) || (({ int64_t alir_e83_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"int")))))))); int64_t alir_e83_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e83_r = (alir_e83_0  == alir_e83_1); alir_e83_r; }))))) {
alir_baris = 1519;
return ((((1LL))));
}
alir_baris = 1521;
if ((alir_baris = 1521, ((({ int64_t alir_e84_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"long")))))))); int64_t alir_e84_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e84_r = (alir_e84_0  == alir_e84_1); alir_e84_r; })) || (({ int64_t alir_e85_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"register")))))))); int64_t alir_e85_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e85_r = (alir_e85_0  == alir_e85_1); alir_e85_r; })) || (({ int64_t alir_e86_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"restrict")))))))); int64_t alir_e86_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e86_r = (alir_e86_0  == alir_e86_1); alir_e86_r; }))))) {
alir_baris = 1522;
return ((((1LL))));
}
alir_baris = 1524;
if ((alir_baris = 1524, ((({ int64_t alir_e87_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"return")))))))); int64_t alir_e87_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e87_r = (alir_e87_0  == alir_e87_1); alir_e87_r; })) || (({ int64_t alir_e88_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"short")))))))); int64_t alir_e88_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e88_r = (alir_e88_0  == alir_e88_1); alir_e88_r; })) || (({ int64_t alir_e89_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"signed")))))))); int64_t alir_e89_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e89_r = (alir_e89_0  == alir_e89_1); alir_e89_r; }))))) {
alir_baris = 1525;
return ((((1LL))));
}
alir_baris = 1527;
if ((alir_baris = 1527, ((({ int64_t alir_e90_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"sizeof")))))))); int64_t alir_e90_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e90_r = (alir_e90_0  == alir_e90_1); alir_e90_r; })) || (({ int64_t alir_e91_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"static")))))))); int64_t alir_e91_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e91_r = (alir_e91_0  == alir_e91_1); alir_e91_r; })) || (({ int64_t alir_e92_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"struct")))))))); int64_t alir_e92_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e92_r = (alir_e92_0  == alir_e92_1); alir_e92_r; }))))) {
alir_baris = 1528;
return ((((1LL))));
}
alir_baris = 1530;
if ((alir_baris = 1530, ((({ int64_t alir_e93_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"switch")))))))); int64_t alir_e93_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e93_r = (alir_e93_0  == alir_e93_1); alir_e93_r; })) || (({ int64_t alir_e94_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"typedef")))))))); int64_t alir_e94_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e94_r = (alir_e94_0  == alir_e94_1); alir_e94_r; })) || (({ int64_t alir_e95_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"union")))))))); int64_t alir_e95_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e95_r = (alir_e95_0  == alir_e95_1); alir_e95_r; }))))) {
alir_baris = 1531;
return ((((1LL))));
}
alir_baris = 1533;
if ((alir_baris = 1533, ((({ int64_t alir_e96_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"unsigned")))))))); int64_t alir_e96_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e96_r = (alir_e96_0  == alir_e96_1); alir_e96_r; })) || (({ int64_t alir_e97_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"void")))))))); int64_t alir_e97_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e97_r = (alir_e97_0  == alir_e97_1); alir_e97_r; })) || (({ int64_t alir_e98_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"volatile")))))))); int64_t alir_e98_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e98_r = (alir_e98_0  == alir_e98_1); alir_e98_r; }))))) {
alir_baris = 1534;
return ((((1LL))));
}
alir_baris = 1536;
if ((alir_baris = 1536, ((({ int64_t alir_e99_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"while")))))))); int64_t alir_e99_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e99_r = (alir_e99_0  == alir_e99_1); alir_e99_r; })) || (({ int64_t alir_e100_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Bool")))))))); int64_t alir_e100_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e100_r = (alir_e100_0  == alir_e100_1); alir_e100_r; })) || (({ int64_t alir_e101_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Complex")))))))); int64_t alir_e101_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e101_r = (alir_e101_0  == alir_e101_1); alir_e101_r; }))))) {
alir_baris = 1537;
return ((((1LL))));
}
alir_baris = 1539;
if ((alir_baris = 1539, ((({ int64_t alir_e102_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"_Imaginary")))))))); int64_t alir_e102_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e102_r = (alir_e102_0  == alir_e102_1); alir_e102_r; })) || (({ int64_t alir_e103_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"main")))))))); int64_t alir_e103_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e103_r = (alir_e103_0  == alir_e103_1); alir_e103_r; })) || (({ int64_t alir_e104_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"printf")))))))); int64_t alir_e104_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e104_r = (alir_e104_0  == alir_e104_1); alir_e104_r; }))))) {
alir_baris = 1540;
return ((((1LL))));
}
alir_baris = 1542;
if ((alir_baris = 1542, ((({ int64_t alir_e105_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fprintf")))))))); int64_t alir_e105_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e105_r = (alir_e105_0  == alir_e105_1); alir_e105_r; })) || (({ int64_t alir_e106_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fopen")))))))); int64_t alir_e106_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e106_r = (alir_e106_0  == alir_e106_1); alir_e106_r; })) || (({ int64_t alir_e107_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fclose")))))))); int64_t alir_e107_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e107_r = (alir_e107_0  == alir_e107_1); alir_e107_r; }))))) {
alir_baris = 1543;
return ((((1LL))));
}
alir_baris = 1545;
if ((alir_baris = 1545, ((({ int64_t alir_e108_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fgetc")))))))); int64_t alir_e108_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e108_r = (alir_e108_0  == alir_e108_1); alir_e108_r; })) || (({ int64_t alir_e109_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fputc")))))))); int64_t alir_e109_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e109_r = (alir_e109_0  == alir_e109_1); alir_e109_r; })) || (({ int64_t alir_e110_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"fputs")))))))); int64_t alir_e110_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e110_r = (alir_e110_0  == alir_e110_1); alir_e110_r; }))))) {
alir_baris = 1546;
return ((((1LL))));
}
alir_baris = 1548;
if ((alir_baris = 1548, ((({ int64_t alir_e111_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"strlen")))))))); int64_t alir_e111_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e111_r = (alir_e111_0  == alir_e111_1); alir_e111_r; })) || (({ int64_t alir_e112_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"exit")))))))); int64_t alir_e112_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e112_r = (alir_e112_0  == alir_e112_1); alir_e112_r; })) || (({ int64_t alir_e113_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"malloc")))))))); int64_t alir_e113_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e113_r = (alir_e113_0  == alir_e113_1); alir_e113_r; }))))) {
alir_baris = 1549;
return ((((1LL))));
}
alir_baris = 1551;
if ((alir_baris = 1551, ((({ int64_t alir_e114_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"free")))))))); int64_t alir_e114_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e114_r = (alir_e114_0  == alir_e114_1); alir_e114_r; })) || (({ int64_t alir_e115_0 = (int64_t)(intptr_t)((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"NULL")))))))); int64_t alir_e115_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e115_r = (alir_e115_0  == alir_e115_1); alir_e115_r; }))))) {
alir_baris = 1552;
return ((((1LL))));
}
alir_baris = 1554;
return ((((0LL))));
    return 0;
}

int64_t u_bind_sym(int64_t u_idx, int64_t u_ty) {
    (void)u_idx;
    (void)u_ty;
alir_baris = 1558;
int64_t u_k = 0;
alir_baris = 1559;
int64_t u_done = 0;
alir_baris = 1560;
if ((alir_baris = 1560, ((({ int64_t alir_e116_0 = (int64_t)(intptr_t)((u_is_c_reserved_name(((((u_idx))))))); int64_t alir_e116_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e116_r = (alir_e116_0  == alir_e116_1); alir_e116_r; }))))) {
alir_baris = 1561;
(void)(((((u_tpos)))) = ((((u_idx)))));
alir_baris = 1562;
(void)(((((u_fail(((((((int64_t)(intptr_t)"name is reserved\n")))))))))));
}
alir_baris = 1564;
if ((alir_baris = 1564, ((((u_scope_depth) == (0LL)) && (({ int64_t alir_c117_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c117_1 = (0LL); (alir_c117_0  >= alir_c117_1); })))))) {
alir_baris = 1565;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
alir_baris = 1567;
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
alir_baris = 1568;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 1569;
while ((alir_baris = 1569, ((((u_k >= 0LL)) && ((u_done) == (0LL)))))) {
alir_baris = 1570;
if ((alir_baris = 1570, ((((u_sym_depth[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))]) != (u_scope_depth)))))) {
alir_baris = 1571;
(void)(((((u_done)))) = ((((1LL)))));
} else {
alir_baris = 1573;
if ((alir_baris = 1573, ((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1574;
(void)(((((u_fail(((((((int64_t)(intptr_t)"variable already declared in this scope\n")))))))))));
}
alir_baris = 1576;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
}
alir_baris = 1579;
if ((alir_baris = 1579, ((((u_sym_count >= 8192LL)))))) {
alir_baris = 1580;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many variables\n")))))))))));
}
alir_baris = 1582;
(void)(({ int64_t *alir_p118 = &(((((u_sym_tok[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))]))))); int64_t alir_v118 = (((((u_idx))))); *alir_p118 = alir_v118; (void)0; }));
alir_baris = 1583;
(void)(({ int64_t *alir_p119 = &(((((u_sym_ty[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_ty)/sizeof(u_sym_ty[0])))]))))); int64_t alir_v119 = (((((u_ty))))); *alir_p119 = alir_v119; (void)0; }));
alir_baris = 1584;
(void)(({ int64_t *alir_p120 = &(((((u_sym_depth[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))]))))); int64_t alir_v120 = (((((u_scope_depth))))); *alir_p120 = alir_v120; (void)0; }));
alir_baris = 1585;
(void)(({ int64_t *alir_p121 = &(((((u_rng_ok[alir_idx((int64_t)(((((u_sym_count))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]))))); int64_t alir_v121 = (((((0LL))))); *alir_p121 = alir_v121; (void)0; }));
alir_baris = 1586;
(void)(((((u_sym_count)))) = ((((alir_addsub(u_sym_count, (int64_t)0, 1LL))))));
alir_baris = 1587;
return ((((0LL))));
    return 0;
}

int64_t u_enter_scope(void) {
alir_baris = 1591;
if ((alir_baris = 1591, ((((u_scope_depth >= 128LL)))))) {
alir_baris = 1592;
(void)(((((u_fail(((((((int64_t)(intptr_t)"block nesting too deep\n")))))))))));
}
alir_baris = 1594;
(void)(((((u_scope_depth)))) = ((((alir_addsub(u_scope_depth, (int64_t)0, 1LL))))));
alir_baris = 1595;
return ((((0LL))));
    return 0;
}

int64_t u_leave_scope(void) {
alir_baris = 1599;
while ((alir_baris = 1599, ((((u_sym_count > 0LL)) && ((u_sym_depth[alir_idx((int64_t)(((((alir_addsub(u_sym_count, (int64_t)1, 1LL)))))), (int64_t)(sizeof(u_sym_depth)/sizeof(u_sym_depth[0])))]) == (u_scope_depth)))))) {
alir_baris = 1600;
(void)(((((u_sym_count)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
}
alir_baris = 1602;
(void)(((((u_scope_depth)))) = ((((alir_addsub(u_scope_depth, (int64_t)1, 1LL))))));
alir_baris = 1603;
return ((((0LL))));
    return 0;
}

int64_t u_fn_slot(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1607;
int64_t u_k = 0;
alir_baris = 1608;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1609;
while ((alir_baris = 1609, ((((u_k < u_fn_count)))))) {
alir_baris = 1610;
if ((alir_baris = 1610, ((((u_token_text_equal(((((u_fn_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_fn_tok)/sizeof(u_fn_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1611;
return ((((u_k))));
}
alir_baris = 1613;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1615;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_fn_register(int64_t u_name_idx, int64_t u_ret, int64_t u_np) {
    (void)u_name_idx;
    (void)u_ret;
    (void)u_np;
alir_baris = 1619;
int64_t u_k = 0;
alir_baris = 1620;
if ((alir_baris = 1620, ((({ int64_t alir_e122_0 = (int64_t)(intptr_t)((u_is_builtin_name(((((u_name_idx))))))); int64_t alir_e122_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e122_r = (alir_e122_0  == alir_e122_1); alir_e122_r; })) || (({ int64_t alir_e123_0 = (int64_t)(intptr_t)((u_is_c_reserved_name(((((u_name_idx))))))); int64_t alir_e123_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e123_r = (alir_e123_0  == alir_e123_1); alir_e123_r; }))))) {
alir_baris = 1621;
(void)(((((u_tpos)))) = ((((u_name_idx)))));
alir_baris = 1622;
(void)(((((u_fail(((((((int64_t)(intptr_t)"function name is reserved\n")))))))))));
}
alir_baris = 1624;
if ((alir_baris = 1624, (((({ int64_t alir_c124_0 = (u_fn_slot(((((u_name_idx)))))); int64_t alir_c124_1 = (0LL); (alir_c124_0  >= alir_c124_1); })))))) {
alir_baris = 1625;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: function already declared\n")))))))))));
}
alir_baris = 1627;
if ((alir_baris = 1627, ((((u_fn_count >= 512LL)))))) {
alir_baris = 1628;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many functions\n")))))))))));
}
alir_baris = 1630;
(void)(({ int64_t *alir_p125 = &(((((u_fn_tok[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_tok)/sizeof(u_fn_tok[0])))]))))); int64_t alir_v125 = (((((u_name_idx))))); *alir_p125 = alir_v125; (void)0; }));
alir_baris = 1631;
(void)(({ int64_t *alir_p126 = &(((((u_fn_ret[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))]))))); int64_t alir_v126 = (((((u_ret))))); *alir_p126 = alir_v126; (void)0; }));
alir_baris = 1632;
(void)(({ int64_t *alir_p127 = &(((((u_fn_np[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))]))))); int64_t alir_v127 = (((((u_np))))); *alir_p127 = alir_v127; (void)0; }));
alir_baris = 1633;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1634;
while ((alir_baris = 1634, ((((u_k < u_np)))))) {
alir_baris = 1635;
(void)(({ int64_t *alir_p128 = &(((((u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_fn_count, (int64_t)0, 16LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))]))))); int64_t alir_v128 = (((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))); *alir_p128 = alir_v128; (void)0; }));
alir_baris = 1636;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1638;
(void)(({ int64_t *alir_p129 = &(((((u_fn_ext[alir_idx((int64_t)(((((u_fn_count))))), (int64_t)(sizeof(u_fn_ext)/sizeof(u_fn_ext[0])))]))))); int64_t alir_v129 = (((((u_sig_extern))))); *alir_p129 = alir_v129; (void)0; }));
alir_baris = 1639;
(void)(((((u_fn_count)))) = ((((alir_addsub(u_fn_count, (int64_t)0, 1LL))))));
alir_baris = 1640;
return ((((0LL))));
    return 0;
}

int64_t u_need_int(int64_t u_what) {
    (void)u_what;
alir_baris = 1644;
if ((alir_baris = 1644, ((((u_last_type) != (1LL)))))) {
alir_baris = 1645;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1647;
return ((((0LL))));
    return 0;
}

int64_t u_need_teks(int64_t u_what) {
    (void)u_what;
alir_baris = 1651;
if ((alir_baris = 1651, ((((u_last_type) != (2LL)))))) {
alir_baris = 1652;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1654;
return ((((0LL))));
    return 0;
}

int64_t u_need_array(int64_t u_what) {
    (void)u_what;
alir_baris = 1658;
if ((alir_baris = 1658, ((((u_last_type) != (3LL)))))) {
alir_baris = 1659;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1661;
return ((((0LL))));
    return 0;
}

int64_t u_need_bool(int64_t u_what) {
    (void)u_what;
alir_baris = 1665;
if ((alir_baris = 1665, ((((u_last_type) != (4LL)))))) {
alir_baris = 1666;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1668;
return ((((0LL))));
    return 0;
}

int64_t u_need_ptr(int64_t u_what) {
    (void)u_what;
alir_baris = 1672;
if ((alir_baris = 1672, ((((u_last_type) != (5LL)))))) {
alir_baris = 1673;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1675;
return ((((0LL))));
    return 0;
}

int64_t u_need_daftar(int64_t u_what) {
    (void)u_what;
alir_baris = 1679;
if ((alir_baris = 1679, ((((u_last_type) != (6LL)))))) {
alir_baris = 1680;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1682;
return ((((0LL))));
    return 0;
}

int64_t u_need_cond(int64_t u_what) {
    (void)u_what;
alir_baris = 1686;
if ((alir_baris = 1686, ((((u_last_type) != (1LL)) && ((u_last_type) != (4LL)))))) {
alir_baris = 1687;
(void)(((((u_fail(((((u_what))))))))));
}
alir_baris = 1689;
return ((((0LL))));
    return 0;
}

int64_t u_li_scan(int64_t u_p) {
    (void)u_p;
alir_baris = 1702;
int64_t u_neg = 0;
alir_baris = 1703;
int64_t u_v = 0;
alir_baris = 1704;
int64_t u_q = 0;
alir_baris = 1705;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 1706;
while ((alir_baris = 1706, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 1707;
(void)(((((u_neg)))) = ((((alir_addsub(1LL, (int64_t)1, u_neg))))));
alir_baris = 1708;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 1710;
if ((alir_baris = 1710, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 1711;
(void)(((((u_li_depth)))) = ((((alir_addsub(u_li_depth, (int64_t)0, 1LL))))));
alir_baris = 1712;
if ((alir_baris = 1712, ((((u_li_depth > 256LL)))))) {
alir_baris = 1713;
(void)(((((u_li_ok)))) = ((((0LL)))));
alir_baris = 1714;
(void)(((((u_li_depth)))) = ((((alir_addsub(u_li_depth, (int64_t)1, 1LL))))));
alir_baris = 1715;
return ((((u_p))));
}
alir_baris = 1717;
(void)(((((u_q)))) = ((((u_li_scan(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1718;
(void)(((((u_li_depth)))) = ((((alir_addsub(u_li_depth, (int64_t)1, 1LL))))));
alir_baris = 1719;
if ((alir_baris = 1719, ((((u_li_ok) == (0LL)))))) {
alir_baris = 1720;
return ((((u_q))));
}
alir_baris = 1722;
if ((alir_baris = 1722, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 1723;
(void)(((((u_li_ok)))) = ((((0LL)))));
alir_baris = 1724;
return ((((u_q))));
}
alir_baris = 1726;
(void)(((((u_p)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
alir_baris = 1727;
if ((alir_baris = 1727, ((((u_li_ok) == (2LL)))))) {
alir_baris = 1728;
return ((((u_p))));
}
alir_baris = 1730;
(void)(((((u_v)))) = ((((u_li_val)))));
} else if ((alir_baris = 1731, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)))))) {
alir_baris = 1732;
if ((alir_baris = 1732, ((((u_tmin[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 1733;
if ((alir_baris = 1733, ((((u_neg) == (0LL)))))) {
alir_baris = 1734;
(void)(((((u_li_ok)))) = ((((2LL)))));
alir_baris = 1735;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1737;
(void)(((((u_li_val)))) = ((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL))))));
alir_baris = 1738;
(void)(((((u_li_ok)))) = ((((1LL)))));
alir_baris = 1739;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1741;
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 1742;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else {
alir_baris = 1744;
(void)(((((u_li_ok)))) = ((((0LL)))));
alir_baris = 1745;
return ((((u_p))));
}

alir_baris = 1747;
if ((alir_baris = 1747, ((((u_neg) == (1LL)))))) {
alir_baris = 1748;
if ((alir_baris = 1748, ((((u_v) == ((((((alir_addsub(alir_addsub(0LL, (int64_t)1, 9223372036854775807LL), (int64_t)1, 1LL)))))))))))) {
alir_baris = 1749;
(void)(((((u_li_ok)))) = ((((2LL)))));
alir_baris = 1750;
return ((((u_p))));
}
alir_baris = 1752;
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
alir_baris = 1754;
(void)(((((u_li_ok)))) = ((((1LL)))));
alir_baris = 1755;
(void)(((((u_li_val)))) = ((((u_v)))));
alir_baris = 1756;
return ((((u_p))));
    return 0;
}

int64_t u_cc_primary(int64_t u_p) {
    (void)u_p;
alir_baris = 1760;
int64_t u_neg = 0;
alir_baris = 1761;
int64_t u_v = 0;
alir_baris = 1762;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 1763;
if ((alir_baris = 1763, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 1764;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 1765;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 1767;
if ((alir_baris = 1767, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 1768;
(void)(((((u_cc_depth)))) = ((((alir_addsub(u_cc_depth, (int64_t)0, 1LL))))));
alir_baris = 1769;
if ((alir_baris = 1769, ((((u_cc_depth > 256LL)))))) {
alir_baris = 1770;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
alir_baris = 1772;
(void)(((((u_p)))) = ((((u_cc_expr(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1773;
(void)(((((u_cc_depth)))) = ((((alir_addsub(u_cc_depth, (int64_t)1, 1LL))))));
alir_baris = 1774;
if ((alir_baris = 1774, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1775;
return ((((u_p))));
}
alir_baris = 1777;
if ((alir_baris = 1777, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 1778;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1779;
return ((((u_p))));
}
alir_baris = 1781;
if ((alir_baris = 1781, ((((u_neg) == (1LL)))))) {
alir_baris = 1782;
(void)(((((u_cc_val)))) = ((((alir_addsub(0LL, (int64_t)1, u_cc_val))))));
}
alir_baris = 1784;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1786;
if ((alir_baris = 1786, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL)))))) {
alir_baris = 1787;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1788;
return ((((u_p))));
}
alir_baris = 1790;
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 1791;
if ((alir_baris = 1791, ((((u_v < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_v > 1000000000LL)))))) {
alir_baris = 1792;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1793;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 1795;
if ((alir_baris = 1795, ((((u_neg) == (1LL)))))) {
alir_baris = 1796;
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
alir_baris = 1798;
(void)(((((u_cc_val)))) = ((((u_v)))));
alir_baris = 1799;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
    return 0;
}

int64_t u_cc_expr(int64_t u_p) {
    (void)u_p;
alir_baris = 1803;
int64_t u_op = 0;
alir_baris = 1804;
int64_t u_sign = 0;
alir_baris = 1805;
int64_t u_sum = 0;
alir_baris = 1806;
int64_t u_term = 0;
alir_baris = 1807;
int64_t u_rhs = 0;
alir_baris = 1808;
int64_t u_done = 0;
alir_baris = 1809;
(void)(((((u_p)))) = ((((u_cc_primary(((((u_p))))))))));
alir_baris = 1810;
if ((alir_baris = 1810, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1811;
return ((((u_p))));
}
alir_baris = 1813;
(void)(((((u_term)))) = ((((u_cc_val)))));
alir_baris = 1814;
(void)(((((u_sum)))) = ((((0LL)))));
alir_baris = 1815;
(void)(((((u_sign)))) = ((((1LL)))));
alir_baris = 1816;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 1817;
while ((alir_baris = 1817, ((((u_done) == (0LL)))))) {
alir_baris = 1818;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 1819;
if ((alir_baris = 1819, ((((u_op) == (6LL)))))) {
alir_baris = 1820;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1821;
if ((alir_baris = 1821, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1822;
return ((((u_p))));
}
alir_baris = 1824;
(void)(((((u_rhs)))) = ((((u_cc_val)))));
alir_baris = 1825;
if ((alir_baris = 1825, ((((u_term < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_term > 1000000000LL))) || (((u_rhs < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_rhs > 1000000000LL)))))) {
alir_baris = 1826;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1827;
return ((((u_p))));
}
alir_baris = 1829;
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)0, u_rhs))))));
alir_baris = 1830;
if ((alir_baris = 1830, ((((u_term < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_term > 1000000000LL)))))) {
alir_baris = 1831;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1832;
return ((((u_p))));
}
} else if ((alir_baris = 1834, ((((u_op) == (7LL)))))) {
alir_baris = 1835;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1836;
if ((alir_baris = 1836, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1837;
return ((((u_p))));
}
alir_baris = 1839;
(void)(((((u_rhs)))) = ((((u_cc_val)))));
alir_baris = 1840;
if ((alir_baris = 1840, ((((u_rhs) == (0LL)))))) {
alir_baris = 1841;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1842;
return ((((u_p))));
}
alir_baris = 1844;
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)1, u_rhs))))));
alir_baris = 1845;
if ((alir_baris = 1845, ((((u_term < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_term > 1000000000LL)))))) {
alir_baris = 1846;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1847;
return ((((u_p))));
}
} else if ((alir_baris = 1849, ((((u_op) == (8LL)))))) {
alir_baris = 1850;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1851;
if ((alir_baris = 1851, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1852;
return ((((u_p))));
}
alir_baris = 1854;
(void)(((((u_rhs)))) = ((((u_cc_val)))));
alir_baris = 1855;
if ((alir_baris = 1855, ((((u_rhs) == (0LL)))))) {
alir_baris = 1856;
(void)(((((u_cc_ok)))) = ((((0LL)))));
alir_baris = 1857;
return ((((u_p))));
}
alir_baris = 1859;
(void)(((((u_term)))) = ((((alir_muldivmod(u_term, (int64_t)2, u_rhs))))));
} else if ((alir_baris = 1860, ((((u_op) == (4LL)))))) {
alir_baris = 1861;
(void)(((((u_sum)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
alir_baris = 1862;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1863;
if ((alir_baris = 1863, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1864;
return ((((u_p))));
}
alir_baris = 1866;
(void)(((((u_term)))) = ((((u_cc_val)))));
alir_baris = 1867;
(void)(((((u_sign)))) = ((((1LL)))));
} else if ((alir_baris = 1868, ((((u_op) == (5LL)))))) {
alir_baris = 1869;
(void)(((((u_sum)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
alir_baris = 1870;
(void)(((((u_p)))) = ((((u_cc_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 1871;
if ((alir_baris = 1871, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1872;
return ((((u_p))));
}
alir_baris = 1874;
(void)(((((u_term)))) = ((((u_cc_val)))));
alir_baris = 1875;
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
alir_baris = 1877;
(void)(((((u_done)))) = ((((1LL)))));
}




}
alir_baris = 1880;
(void)(((((u_cc_val)))) = ((((alir_addsub(u_sum, (int64_t)0, alir_muldivmod(u_sign, (int64_t)0, u_term)))))));
alir_baris = 1881;
return ((((u_p))));
    return 0;
}

int64_t u_check_static_index(int64_t u_name_idx, int64_t u_size) {
    (void)u_name_idx;
    (void)u_size;
alir_baris = 1885;
int64_t u_p = 0;
alir_baris = 1886;
(void)(((((u_cc_index_hit)))) = ((((0LL)))));
alir_baris = 1887;
if ((alir_baris = 1887, ((((u_size < 0LL)))))) {
alir_baris = 1888;
return ((((0LL))));
}
alir_baris = 1890;
(void)(((((u_li_ok)))) = ((((0LL)))));
alir_baris = 1891;
(void)(((((u_li_val)))) = ((((0LL)))));
alir_baris = 1892;
(void)(((((u_p)))) = ((((u_li_scan(((((u_tpos))))))))));
alir_baris = 1893;
if ((alir_baris = 1893, ((((u_li_ok) != (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (23LL)))))) {
alir_baris = 1894;
if ((alir_baris = 1894, ((((u_li_ok) == (2LL))) || (((u_li_val < 0LL))) || (((u_li_val >= u_size)))))) {
alir_baris = 1895;
(void)(((((u_fail(((((((int64_t)(intptr_t)"constant array index out of range\n")))))))))));
}
alir_baris = 1897;
(void)(((((u_cc_index_hit)))) = ((((1LL)))));
alir_baris = 1898;
(void)(((((u_cc_index_val)))) = ((((u_li_val)))));
alir_baris = 1899;
return ((((0LL))));
}
alir_baris = 1901;
(void)(((((u_cc_ok)))) = ((((1LL)))));
alir_baris = 1902;
(void)(((((u_p)))) = ((((u_cc_expr(((((u_tpos))))))))));
alir_baris = 1903;
if ((alir_baris = 1903, ((((u_cc_ok) == (0LL)))))) {
alir_baris = 1904;
return ((((0LL))));
}
alir_baris = 1906;
if ((alir_baris = 1906, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (23LL)))))) {
alir_baris = 1907;
return ((((0LL))));
}
alir_baris = 1909;
if ((alir_baris = 1909, ((((u_cc_val < 0LL))) || (((u_cc_val >= u_size)))))) {
alir_baris = 1910;
(void)(((((u_fail(((((((int64_t)(intptr_t)"constant array index out of range\n")))))))))));
}
alir_baris = 1912;
(void)(((((u_cc_index_hit)))) = ((((1LL)))));
alir_baris = 1913;
(void)(((((u_cc_index_val)))) = ((((u_cc_val)))));
alir_baris = 1914;
return ((((0LL))));
    return 0;
}

int64_t u_rng_slot(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1918;
int64_t u_k = 0;
alir_baris = 1919;
if ((alir_baris = 1919, ((((u_scope_depth) == (0LL)) && (({ int64_t alir_c130_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c130_1 = (0LL); (alir_c130_0  >= alir_c130_1); })))))) {
alir_baris = 1920;
(void)(((((u_fail(((((((int64_t)(intptr_t)"nama ganda: name already declared\n")))))))))));
}
alir_baris = 1922;
(void)(((((u_k)))) = ((((alir_addsub(u_sym_count, (int64_t)1, 1LL))))));
alir_baris = 1923;
while ((alir_baris = 1923, ((((u_k >= 0LL)))))) {
alir_baris = 1924;
if ((alir_baris = 1924, ((((u_token_text_equal(((((u_sym_tok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sym_tok)/sizeof(u_sym_tok[0])))])))), ((((u_idx))))))))))) {
alir_baris = 1925;
return ((((u_k))));
}
alir_baris = 1927;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 1929;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_rng_clear(void) {
alir_baris = 1933;
int64_t u_k = 0;
alir_baris = 1934;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1935;
while ((alir_baris = 1935, ((((u_k < u_sym_count)))))) {
alir_baris = 1936;
(void)(({ int64_t *alir_p131 = &(((((u_rng_ok[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]))))); int64_t alir_v131 = (((((0LL))))); *alir_p131 = alir_v131; (void)0; }));
alir_baris = 1937;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1939;
return ((((0LL))));
    return 0;
}

int64_t u_rng_set(int64_t u_idx, int64_t u_value) {
    (void)u_idx;
    (void)u_value;
alir_baris = 1943;
int64_t u_s = 0;
alir_baris = 1944;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1945;
if ((alir_baris = 1945, ((((u_s >= 0LL)))))) {
alir_baris = 1946;
(void)(({ int64_t *alir_p132 = &(((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]))))); int64_t alir_v132 = (((((1LL))))); *alir_p132 = alir_v132; (void)0; }));
alir_baris = 1947;
(void)(({ int64_t *alir_p133 = &(((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))]))))); int64_t alir_v133 = (((((u_value))))); *alir_p133 = alir_v133; (void)0; }));
}
alir_baris = 1949;
return ((((0LL))));
    return 0;
}

int64_t u_rng_unset(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1953;
int64_t u_s = 0;
alir_baris = 1954;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1955;
if ((alir_baris = 1955, ((((u_s >= 0LL)))))) {
alir_baris = 1956;
(void)(({ int64_t *alir_p134 = &(((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]))))); int64_t alir_v134 = (((((0LL))))); *alir_p134 = alir_v134; (void)0; }));
}
alir_baris = 1958;
return ((((0LL))));
    return 0;
}

int64_t u_rng_get(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1962;
int64_t u_s = 0;
alir_baris = 1963;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1964;
if ((alir_baris = 1964, ((((u_s >= 0LL)) && ((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]) == (1LL)))))) {
alir_baris = 1965;
(void)(((((u_rng_last)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
alir_baris = 1966;
return ((((1LL))));
}
alir_baris = 1968;
return ((((0LL))));
    return 0;
}

int64_t u_rng_const_until(int64_t u_start, int64_t u_terminator) {
    (void)u_start;
    (void)u_terminator;
alir_baris = 1972;
int64_t u_p = 0;
alir_baris = 1973;
(void)(((((u_cc_ok)))) = ((((1LL)))));
alir_baris = 1974;
(void)(((((u_p)))) = ((((u_cc_expr(((((u_start))))))))));
alir_baris = 1975;
if ((alir_baris = 1975, ((((u_cc_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (u_terminator)))))) {
alir_baris = 1976;
(void)(((((u_rng_last)))) = ((((u_cc_val)))));
alir_baris = 1977;
return ((((1LL))));
}
alir_baris = 1979;
return ((((0LL))));
    return 0;
}

int64_t u_lp_invalidate(void) {
alir_baris = 1983;
int64_t u_k = 0;
alir_baris = 1984;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 1985;
while ((alir_baris = 1985, ((((u_k < u_lp_count)))))) {
alir_baris = 1986;
(void)(({ int64_t *alir_p135 = &(((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]))))); int64_t alir_v135 = (((((0LL))))); *alir_p135 = alir_v135; (void)0; }));
alir_baris = 1987;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 1989;
return ((((0LL))));
    return 0;
}

int64_t u_lp_drop(int64_t u_idx) {
    (void)u_idx;
alir_baris = 1993;
int64_t u_s = 0;
alir_baris = 1994;
int64_t u_k = 0;
alir_baris = 1995;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_idx))))))))));
alir_baris = 1996;
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
alir_baris = 1997;
while ((alir_baris = 1997, ((((u_k >= 0LL)))))) {
alir_baris = 1998;
if ((alir_baris = 1998, ((((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s))) || (((u_lp_bound[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))]) == (u_s)))))) {
alir_baris = 1999;
(void)(({ int64_t *alir_p136 = &(((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]))))); int64_t alir_v136 = (((((0LL))))); *alir_p136 = alir_v136; (void)0; }));
}
alir_baris = 2001;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 2003;
return ((((0LL))));
    return 0;
}

int64_t u_iv_edge(void) {
alir_baris = 2007;
if ((alir_baris = 2007, ((((u_iv_lo < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_iv_hi > 1000000000LL)))))) {
alir_baris = 2008;
(void)(((((u_iv_ok)))) = ((((0LL)))));
}
alir_baris = 2010;
return ((((0LL))));
    return 0;
}

int64_t u_iv_add(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 2014;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_alo, (int64_t)0, u_blo))))));
alir_baris = 2015;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_ahi, (int64_t)0, u_bhi))))));
alir_baris = 2016;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_sub(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 2020;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_alo, (int64_t)1, u_bhi))))));
alir_baris = 2021;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_ahi, (int64_t)1, u_blo))))));
alir_baris = 2022;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_mul(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 2026;
int64_t u_p1 = 0;
alir_baris = 2027;
int64_t u_p2 = 0;
alir_baris = 2028;
int64_t u_p3 = 0;
alir_baris = 2029;
int64_t u_p4 = 0;
alir_baris = 2030;
int64_t u_mn = 0;
alir_baris = 2031;
int64_t u_mx = 0;
alir_baris = 2032;
(void)(((((u_p1)))) = ((((alir_muldivmod(u_alo, (int64_t)0, u_blo))))));
alir_baris = 2033;
(void)(((((u_p2)))) = ((((alir_muldivmod(u_alo, (int64_t)0, u_bhi))))));
alir_baris = 2034;
(void)(((((u_p3)))) = ((((alir_muldivmod(u_ahi, (int64_t)0, u_blo))))));
alir_baris = 2035;
(void)(((((u_p4)))) = ((((alir_muldivmod(u_ahi, (int64_t)0, u_bhi))))));
alir_baris = 2036;
(void)(((((u_mn)))) = ((((u_p1)))));
alir_baris = 2037;
(void)(((((u_mx)))) = ((((u_p1)))));
alir_baris = 2038;
if ((alir_baris = 2038, ((((u_p2 < u_mn)))))) {
alir_baris = 2039;
(void)(((((u_mn)))) = ((((u_p2)))));
}
alir_baris = 2041;
if ((alir_baris = 2041, ((((u_p2 > u_mx)))))) {
alir_baris = 2042;
(void)(((((u_mx)))) = ((((u_p2)))));
}
alir_baris = 2044;
if ((alir_baris = 2044, ((((u_p3 < u_mn)))))) {
alir_baris = 2045;
(void)(((((u_mn)))) = ((((u_p3)))));
}
alir_baris = 2047;
if ((alir_baris = 2047, ((((u_p3 > u_mx)))))) {
alir_baris = 2048;
(void)(((((u_mx)))) = ((((u_p3)))));
}
alir_baris = 2050;
if ((alir_baris = 2050, ((((u_p4 < u_mn)))))) {
alir_baris = 2051;
(void)(((((u_mn)))) = ((((u_p4)))));
}
alir_baris = 2053;
if ((alir_baris = 2053, ((((u_p4 > u_mx)))))) {
alir_baris = 2054;
(void)(((((u_mx)))) = ((((u_p4)))));
}
alir_baris = 2056;
(void)(((((u_iv_lo)))) = ((((u_mn)))));
alir_baris = 2057;
(void)(((((u_iv_hi)))) = ((((u_mx)))));
alir_baris = 2058;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_div(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 2062;
if ((alir_baris = 2062, ((((u_blo) != (u_bhi))) || (((u_blo <= 0LL)))))) {
alir_baris = 2063;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2064;
return ((((0LL))));
}
alir_baris = 2066;
(void)(((((u_iv_lo)))) = ((((alir_muldivmod(u_alo, (int64_t)1, u_blo))))));
alir_baris = 2067;
(void)(((((u_iv_hi)))) = ((((alir_muldivmod(u_ahi, (int64_t)1, u_bhi))))));
alir_baris = 2068;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_mod(int64_t u_alo, int64_t u_ahi, int64_t u_blo, int64_t u_bhi) {
    (void)u_alo;
    (void)u_ahi;
    (void)u_blo;
    (void)u_bhi;
alir_baris = 2072;
int64_t u_c = 0;
alir_baris = 2073;
if ((alir_baris = 2073, ((((u_blo) != (u_bhi))) || (((u_blo <= 0LL)))))) {
alir_baris = 2074;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2075;
return ((((0LL))));
}
alir_baris = 2077;
(void)(((((u_c)))) = ((((u_blo)))));
alir_baris = 2078;
if ((alir_baris = 2078, ((((u_c) == (1LL)))))) {
alir_baris = 2079;
(void)(((((u_iv_lo)))) = ((((0LL)))));
alir_baris = 2080;
(void)(((((u_iv_hi)))) = ((((0LL)))));
alir_baris = 2081;
return ((((0LL))));
}
alir_baris = 2083;
if ((alir_baris = 2083, ((((u_alo >= 0LL)))))) {
alir_baris = 2084;
(void)(((((u_iv_lo)))) = ((((0LL)))));
alir_baris = 2085;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_c, (int64_t)1, 1LL))))));
} else if ((alir_baris = 2086, ((((u_ahi <= 0LL)))))) {
alir_baris = 2087;
(void)(((((u_iv_lo)))) = ((((alir_addsub(0LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 1LL))))))))))));
alir_baris = 2088;
(void)(((((u_iv_hi)))) = ((((0LL)))));
} else {
alir_baris = 2090;
(void)(((((u_iv_lo)))) = ((((alir_addsub(0LL, (int64_t)1, (((((alir_addsub(u_c, (int64_t)1, 1LL))))))))))));
alir_baris = 2091;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_c, (int64_t)1, 1LL))))));
}

alir_baris = 2093;
return ((((u_iv_edge()))));
    return 0;
}

int64_t u_iv_ident(int64_t u_tok) {
    (void)u_tok;
alir_baris = 2097;
int64_t u_s = 0;
alir_baris = 2098;
int64_t u_k = 0;
alir_baris = 2099;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_tok))))))))));
alir_baris = 2100;
if ((alir_baris = 2100, ((((u_s < 0LL)))))) {
alir_baris = 2101;
return ((((0LL))));
}
alir_baris = 2103;
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
alir_baris = 2104;
while ((alir_baris = 2104, ((((u_k >= 0LL)))))) {
alir_baris = 2105;
if ((alir_baris = 2105, ((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]) == (1LL)) && ((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s)))))) {
alir_baris = 2106;
if ((alir_baris = 2106, ((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (1LL)))))) {
alir_baris = 2107;
if ((alir_baris = 2107, ((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL)))))) {
alir_baris = 2108;
(void)(((((u_iv_lo)))) = ((((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))));
} else {
alir_baris = 2110;
(void)(((((u_iv_lo)))) = ((((alir_addsub(u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))], (int64_t)0, 1LL))))));
}
alir_baris = 2112;
(void)(((((u_iv_hi)))) = ((((u_lp_start[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))));
} else {
alir_baris = 2114;
(void)(((((u_iv_lo)))) = ((((u_lp_start[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))])))));
alir_baris = 2115;
if ((alir_baris = 2115, ((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL)))))) {
alir_baris = 2116;
(void)(((((u_iv_hi)))) = ((((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))])))));
} else {
alir_baris = 2118;
(void)(((((u_iv_hi)))) = ((((alir_addsub(u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))], (int64_t)1, 1LL))))));
}
}
alir_baris = 2121;
(void)(((((u_iv_edge())))));
alir_baris = 2122;
if ((alir_baris = 2122, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2123;
return ((((0LL))));
}
alir_baris = 2125;
return ((((1LL))));
}
alir_baris = 2127;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 2129;
if ((alir_baris = 2129, ((((u_rng_ok[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_ok)/sizeof(u_rng_ok[0])))]) == (1LL)))))) {
alir_baris = 2130;
(void)(((((u_iv_lo)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
alir_baris = 2131;
(void)(((((u_iv_hi)))) = ((((u_rng_val[alir_idx((int64_t)(((((u_s))))), (int64_t)(sizeof(u_rng_val)/sizeof(u_rng_val[0])))])))));
alir_baris = 2132;
(void)(((((u_iv_edge())))));
alir_baris = 2133;
if ((alir_baris = 2133, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2134;
return ((((0LL))));
}
alir_baris = 2136;
return ((((1LL))));
}
alir_baris = 2138;
return ((((0LL))));
    return 0;
}

int64_t u_iv_primary(int64_t u_p) {
    (void)u_p;
alir_baris = 2142;
int64_t u_neg = 0;
alir_baris = 2143;
int64_t u_v = 0;
alir_baris = 2144;
int64_t u_lo = 0;
alir_baris = 2145;
int64_t u_hi = 0;
alir_baris = 2146;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 2147;
if ((alir_baris = 2147, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 2148;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 2149;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 2151;
if ((alir_baris = 2151, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 2152;
(void)(((((u_iv_depth)))) = ((((alir_addsub(u_iv_depth, (int64_t)0, 1LL))))));
alir_baris = 2153;
if ((alir_baris = 2153, ((((u_iv_depth > 256LL)))))) {
alir_baris = 2154;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2155;
(void)(((((u_iv_depth)))) = ((((alir_addsub(u_iv_depth, (int64_t)1, 1LL))))));
alir_baris = 2156;
return ((((u_p))));
}
alir_baris = 2158;
(void)(((((u_p)))) = ((((u_iv_expr(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2159;
(void)(((((u_iv_depth)))) = ((((alir_addsub(u_iv_depth, (int64_t)1, 1LL))))));
alir_baris = 2160;
if ((alir_baris = 2160, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2161;
return ((((u_p))));
}
alir_baris = 2163;
if ((alir_baris = 2163, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 2164;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2165;
return ((((u_p))));
}
alir_baris = 2167;
if ((alir_baris = 2167, ((((u_neg) == (1LL)))))) {
alir_baris = 2168;
(void)(((((u_lo)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_hi))))));
alir_baris = 2169;
(void)(((((u_hi)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_lo))))));
alir_baris = 2170;
(void)(((((u_iv_lo)))) = ((((u_lo)))));
alir_baris = 2171;
(void)(((((u_iv_hi)))) = ((((u_hi)))));
}
alir_baris = 2173;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2175;
if ((alir_baris = 2175, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)))))) {
alir_baris = 2176;
if ((alir_baris = 2176, ((({ int64_t alir_e137_0 = (int64_t)(intptr_t)((u_iv_ident(((((u_p))))))); int64_t alir_e137_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e137_r = (alir_e137_0  == alir_e137_1); alir_e137_r; }))))) {
alir_baris = 2177;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2178;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2180;
if ((alir_baris = 2180, ((((u_neg) == (1LL)))))) {
alir_baris = 2181;
(void)(((((u_lo)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_hi))))));
alir_baris = 2182;
(void)(((((u_hi)))) = ((((alir_addsub(0LL, (int64_t)1, u_iv_lo))))));
alir_baris = 2183;
(void)(((((u_iv_lo)))) = ((((u_lo)))));
alir_baris = 2184;
(void)(((((u_iv_hi)))) = ((((u_hi)))));
}
alir_baris = 2186;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2188;
if ((alir_baris = 2188, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL)))))) {
alir_baris = 2189;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2190;
return ((((u_p))));
}
alir_baris = 2192;
(void)(((((u_v)))) = ((((u_tval[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 2193;
if ((alir_baris = 2193, ((((u_v < alir_addsub(0LL, (int64_t)1, 1000000000LL)))) || (((u_v > 1000000000LL)))))) {
alir_baris = 2194;
(void)(((((u_iv_ok)))) = ((((0LL)))));
alir_baris = 2195;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
}
alir_baris = 2197;
if ((alir_baris = 2197, ((((u_neg) == (1LL)))))) {
alir_baris = 2198;
(void)(((((u_v)))) = ((((alir_addsub(0LL, (int64_t)1, u_v))))));
}
alir_baris = 2200;
(void)(((((u_iv_lo)))) = ((((u_v)))));
alir_baris = 2201;
(void)(((((u_iv_hi)))) = ((((u_v)))));
alir_baris = 2202;
return ((((alir_addsub(u_p, (int64_t)0, 1LL)))));
    return 0;
}

int64_t u_iv_expr(int64_t u_p) {
    (void)u_p;
alir_baris = 2206;
int64_t u_op = 0;
alir_baris = 2207;
int64_t u_done = 0;
alir_baris = 2208;
int64_t u_sign = 0;
alir_baris = 2209;
int64_t u_tlo = 0;
alir_baris = 2210;
int64_t u_thi = 0;
alir_baris = 2211;
int64_t u_slo = 0;
alir_baris = 2212;
int64_t u_shi = 0;
alir_baris = 2213;
int64_t u_rlo = 0;
alir_baris = 2214;
int64_t u_rhi = 0;
alir_baris = 2215;
(void)(((((u_p)))) = ((((u_iv_primary(((((u_p))))))))));
alir_baris = 2216;
if ((alir_baris = 2216, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2217;
return ((((u_p))));
}
alir_baris = 2219;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2220;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
alir_baris = 2221;
(void)(((((u_slo)))) = ((((0LL)))));
alir_baris = 2222;
(void)(((((u_shi)))) = ((((0LL)))));
alir_baris = 2223;
(void)(((((u_sign)))) = ((((1LL)))));
alir_baris = 2224;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 2225;
while ((alir_baris = 2225, ((((u_done) == (0LL)))))) {
alir_baris = 2226;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2227;
if ((alir_baris = 2227, ((((u_op) == (6LL)))))) {
alir_baris = 2228;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2229;
if ((alir_baris = 2229, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2230;
return ((((u_p))));
}
alir_baris = 2232;
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
alir_baris = 2233;
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
alir_baris = 2234;
(void)(((((u_iv_mul(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
alir_baris = 2235;
if ((alir_baris = 2235, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2236;
return ((((u_p))));
}
alir_baris = 2238;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2239;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if ((alir_baris = 2240, ((((u_op) == (7LL)))))) {
alir_baris = 2241;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2242;
if ((alir_baris = 2242, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2243;
return ((((u_p))));
}
alir_baris = 2245;
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
alir_baris = 2246;
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
alir_baris = 2247;
(void)(((((u_iv_div(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
alir_baris = 2248;
if ((alir_baris = 2248, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2249;
return ((((u_p))));
}
alir_baris = 2251;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2252;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if ((alir_baris = 2253, ((((u_op) == (8LL)))))) {
alir_baris = 2254;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2255;
if ((alir_baris = 2255, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2256;
return ((((u_p))));
}
alir_baris = 2258;
(void)(((((u_rlo)))) = ((((u_iv_lo)))));
alir_baris = 2259;
(void)(((((u_rhi)))) = ((((u_iv_hi)))));
alir_baris = 2260;
(void)(((((u_iv_mod(((((u_tlo)))), ((((u_thi)))), ((((u_rlo)))), ((((u_rhi))))))))));
alir_baris = 2261;
if ((alir_baris = 2261, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2262;
return ((((u_p))));
}
alir_baris = 2264;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2265;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
} else if ((alir_baris = 2266, ((((u_op) == (4LL)))))) {
alir_baris = 2267;
if ((alir_baris = 2267, ((((u_sign) == (1LL)))))) {
alir_baris = 2268;
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
alir_baris = 2270;
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
alir_baris = 2272;
(void)(((((u_slo)))) = ((((u_iv_lo)))));
alir_baris = 2273;
(void)(((((u_shi)))) = ((((u_iv_hi)))));
alir_baris = 2274;
if ((alir_baris = 2274, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2275;
return ((((u_p))));
}
alir_baris = 2277;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2278;
if ((alir_baris = 2278, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2279;
return ((((u_p))));
}
alir_baris = 2281;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2282;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
alir_baris = 2283;
(void)(((((u_sign)))) = ((((1LL)))));
} else if ((alir_baris = 2284, ((((u_op) == (5LL)))))) {
alir_baris = 2285;
if ((alir_baris = 2285, ((((u_sign) == (1LL)))))) {
alir_baris = 2286;
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
alir_baris = 2288;
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
alir_baris = 2290;
(void)(((((u_slo)))) = ((((u_iv_lo)))));
alir_baris = 2291;
(void)(((((u_shi)))) = ((((u_iv_hi)))));
alir_baris = 2292;
if ((alir_baris = 2292, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2293;
return ((((u_p))));
}
alir_baris = 2295;
(void)(((((u_p)))) = ((((u_iv_primary(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2296;
if ((alir_baris = 2296, ((((u_iv_ok) == (0LL)))))) {
alir_baris = 2297;
return ((((u_p))));
}
alir_baris = 2299;
(void)(((((u_tlo)))) = ((((u_iv_lo)))));
alir_baris = 2300;
(void)(((((u_thi)))) = ((((u_iv_hi)))));
alir_baris = 2301;
(void)(((((u_sign)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
alir_baris = 2303;
(void)(((((u_done)))) = ((((1LL)))));
}




}
alir_baris = 2306;
if ((alir_baris = 2306, ((((u_sign) == (1LL)))))) {
alir_baris = 2307;
(void)(((((u_iv_add(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
} else {
alir_baris = 2309;
(void)(((((u_iv_sub(((((u_slo)))), ((((u_shi)))), ((((u_tlo)))), ((((u_thi))))))))));
}
alir_baris = 2311;
return ((((u_p))));
    return 0;
}

int64_t u_iv_safe(int64_t u_start, int64_t u_size) {
    (void)u_start;
    (void)u_size;
alir_baris = 2315;
int64_t u_p = 0;
alir_baris = 2316;
(void)(((((u_iv_ok)))) = ((((1LL)))));
alir_baris = 2317;
(void)(((((u_p)))) = ((((u_iv_expr(((((u_start))))))))));
alir_baris = 2318;
if ((alir_baris = 2318, ((((u_iv_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (23LL)) && ((u_iv_lo >= 0LL)) && ((u_iv_hi < u_size)))))) {
alir_baris = 2319;
return ((((1LL))));
}
alir_baris = 2321;
return ((((0LL))));
    return 0;
}

int64_t u_body_open_after(int64_t u_p) {
    (void)u_p;
alir_baris = 2325;
int64_t u_d = 0;
alir_baris = 2326;
int64_t u_q = 0;
alir_baris = 2327;
(void)(((((u_d)))) = ((((0LL)))));
alir_baris = 2328;
(void)(((((u_q)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
alir_baris = 2329;
while ((alir_baris = 2329, ((((u_q < u_tcount)))))) {
alir_baris = 2330;
if ((alir_baris = 2330, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 2331;
(void)(((((u_d)))) = ((((alir_addsub(u_d, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2332, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2333;
(void)(((((u_d)))) = ((((alir_addsub(u_d, (int64_t)1, 1LL))))));
alir_baris = 2334;
if ((alir_baris = 2334, ((((u_d) == (0LL)))))) {
alir_baris = 2335;
return ((((alir_addsub(u_q, (int64_t)0, 1LL)))));
}
}

alir_baris = 2338;
(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
alir_baris = 2340;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
    return 0;
}

int64_t u_body_safe_for_tracking(int64_t u_open, int64_t u_v, int64_t u_b, int64_t u_desc) {
    (void)u_open;
    (void)u_v;
    (void)u_b;
    (void)u_desc;
alir_baris = 2349;
int64_t u_p = 0;
alir_baris = 2350;
int64_t u_q = 0;
alir_baris = 2351;
int64_t u_depth = 0;
alir_baris = 2352;
if ((alir_baris = 2352, ((((u_open < 0LL)))))) {
alir_baris = 2353;
return ((((0LL))));
}
alir_baris = 2355;
(void)(((((u_depth)))) = ((((1LL)))));
alir_baris = 2356;
(void)(((((u_p)))) = ((((alir_addsub(u_open, (int64_t)0, 1LL))))));
alir_baris = 2357;
while ((alir_baris = 2357, ((((u_depth > 0LL)) && ((u_p < u_tcount)))))) {
alir_baris = 2358;
if ((alir_baris = 2358, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 2359;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 2360;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2361, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 2362;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
alir_baris = 2363;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
} else {
alir_baris = 2365;
if ((alir_baris = 2365, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)))))) {
alir_baris = 2366;
if ((alir_baris = 2366, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 2367;
return ((((0LL))));
}
alir_baris = 2369;
(void)(((((u_q)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
alir_baris = 2370;
while ((alir_baris = 2370, ((((u_q < u_tcount)) && ((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2371;
(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
alir_baris = 2373;
if ((alir_baris = 2373, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)))))) {
alir_baris = 2374;
if ((alir_baris = 2374, ((({ int64_t alir_e138_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_v))))))); int64_t alir_e138_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e138_r = (alir_e138_0  == alir_e138_1); alir_e138_r; }))))) {
alir_baris = 2375;
if ((alir_baris = 2375, ((((u_q) != (alir_addsub(u_p, (int64_t)0, 1LL)))) || (((u_depth) != (1LL)))))) {
alir_baris = 2376;
return ((((0LL))));
}
alir_baris = 2378;
if ((alir_baris = 2378, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL))) || (({ int64_t alir_e139_0 = (int64_t)(intptr_t)((u_token_text_equal(((((alir_addsub(u_p, (int64_t)0, 2LL))))), ((((u_v))))))); int64_t alir_e139_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e139_r = (alir_e139_0  == alir_e139_1); alir_e139_r; }))))) {
alir_baris = 2379;
return ((((0LL))));
}
alir_baris = 2381;
if ((alir_baris = 2381, ((((u_desc) == (1LL)))))) {
alir_baris = 2382;
if ((alir_baris = 2382, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (5LL)))))) {
alir_baris = 2383;
return ((((0LL))));
}
} else {
alir_baris = 2386;
if ((alir_baris = 2386, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (4LL)))))) {
alir_baris = 2387;
return ((((0LL))));
}
}
alir_baris = 2390;
if ((alir_baris = 2390, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))) || (((u_tval[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]) != (1LL))) || (((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 4LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 2391;
return ((((0LL))));
}
alir_baris = 2393;
if ((alir_baris = 2393, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 5LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)))))) {
alir_baris = 2394;
return ((((0LL))));
}
}
alir_baris = 2397;
if ((alir_baris = 2397, ((((u_b >= 0LL)) && ({ int64_t alir_e140_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_b))))))); int64_t alir_e140_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e140_r = (alir_e140_0  == alir_e140_1); alir_e140_r; }))))) {
alir_baris = 2398;
return ((((0LL))));
}
}
}
alir_baris = 2402;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}

}
alir_baris = 2405;
return ((((1LL))));
    return 0;
}

int64_t u_lp_enter(void) {
alir_baris = 2409;
int64_t u_v = 0;
alir_baris = 2410;
int64_t u_b = 0;
alir_baris = 2411;
int64_t u_limit = 0;
alir_baris = 2412;
int64_t u_start = 0;
alir_baris = 2413;
int64_t u_s = 0;
alir_baris = 2414;
int64_t u_bs = 0;
alir_baris = 2415;
int64_t u_desc = 0;
alir_baris = 2416;
int64_t u_open_tok = 0;
alir_baris = 2417;
if ((alir_baris = 2417, ((((u_lp_count >= 64LL)))))) {
alir_baris = 2418;
return ((((0LL))));
}
alir_baris = 2420;
(void)(((((u_v)))) = ((((alir_addsub(u_tpos, (int64_t)0, 2LL))))));
alir_baris = 2421;
if ((alir_baris = 2421, ((((u_tkind[alir_idx((int64_t)(((((u_v))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2422;
return ((((0LL))));
}
alir_baris = 2424;
if ((alir_baris = 2424, ((({ int64_t alir_e141_0 = (int64_t)(intptr_t)((u_lookup_sym(((((u_v))))))); int64_t alir_e141_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e141_r = (alir_e141_0  != alir_e141_1); alir_e141_r; }))))) {
alir_baris = 2425;
return ((((0LL))));
}
alir_baris = 2427;
if ((alir_baris = 2427, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (9LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (11LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (10LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (12LL)))))) {
alir_baris = 2428;
return ((((0LL))));
}
alir_baris = 2430;
(void)(((((u_desc)))) = ((((0LL)))));
alir_baris = 2431;
if ((alir_baris = 2431, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 2432;
(void)(((((u_desc)))) = ((((1LL)))));
}
alir_baris = 2434;
(void)(((((u_b)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2435;
if ((alir_baris = 2435, ((({ int64_t alir_e142_0 = (int64_t)(intptr_t)((u_rng_const_until(((((alir_addsub(u_v, (int64_t)0, 2LL))))), ((((19LL))))))); int64_t alir_e142_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e142_r = (alir_e142_0  == alir_e142_1); alir_e142_r; }))))) {
alir_baris = 2436;
(void)(((((u_limit)))) = ((((u_rng_last)))));
} else if ((alir_baris = 2437, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (3LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)) && ({ int64_t alir_e143_0 = (int64_t)(intptr_t)((u_rng_get(((((alir_addsub(u_v, (int64_t)0, 2LL)))))))); int64_t alir_e143_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e143_r = (alir_e143_0  == alir_e143_1); alir_e143_r; }))))) {
alir_baris = 2438;
(void)(((((u_limit)))) = ((((u_rng_last)))));
alir_baris = 2439;
(void)(((((u_b)))) = ((((alir_addsub(u_v, (int64_t)0, 2LL))))));
} else {
alir_baris = 2441;
return ((((0LL))));
}

alir_baris = 2443;
if ((alir_baris = 2443, ((((u_limit < 0LL)))))) {
alir_baris = 2444;
return ((((0LL))));
}
alir_baris = 2446;
if ((alir_baris = 2446, ((({ int64_t alir_e144_0 = (int64_t)(intptr_t)((u_rng_get(((((u_v))))))); int64_t alir_e144_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e144_r = (alir_e144_0  == alir_e144_1); alir_e144_r; }))))) {
alir_baris = 2447;
return ((((0LL))));
}
alir_baris = 2449;
(void)(((((u_start)))) = ((((u_rng_last)))));
alir_baris = 2450;
if ((alir_baris = 2450, ((((u_start < 0LL)))))) {
alir_baris = 2451;
return ((((0LL))));
}
alir_baris = 2453;
if ((alir_baris = 2453, ((((u_desc) == (1LL)))))) {
alir_baris = 2454;
if ((alir_baris = 2454, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL)))))) {
alir_baris = 2455;
if ((alir_baris = 2455, ((((u_start <= u_limit)))))) {
alir_baris = 2456;
return ((((0LL))));
}
} else {
alir_baris = 2459;
if ((alir_baris = 2459, ((((u_start < u_limit)))))) {
alir_baris = 2460;
return ((((0LL))));
}
}
} else if ((alir_baris = 2463, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL)))))) {
alir_baris = 2464;
if ((alir_baris = 2464, ((((u_start >= u_limit)))))) {
alir_baris = 2465;
return ((((0LL))));
}
} else {
alir_baris = 2468;
if ((alir_baris = 2468, ((((u_start > u_limit)))))) {
alir_baris = 2469;
return ((((0LL))));
}
}

alir_baris = 2472;
(void)(((((u_open_tok)))) = ((((u_body_open_after(((((u_tpos))))))))));
alir_baris = 2473;
if ((alir_baris = 2473, ((({ int64_t alir_e145_0 = (int64_t)(intptr_t)((u_body_safe_for_tracking(((((u_open_tok)))), ((((u_v)))), ((((u_b)))), ((((u_desc))))))); int64_t alir_e145_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e145_r = (alir_e145_0  == alir_e145_1); alir_e145_r; }))))) {
alir_baris = 2474;
return ((((0LL))));
}
alir_baris = 2476;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_v))))))))));
alir_baris = 2477;
(void)(((((u_bs)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2478;
if ((alir_baris = 2478, ((((u_b >= 0LL)))))) {
alir_baris = 2479;
(void)(((((u_bs)))) = ((((u_rng_slot(((((u_b))))))))));
}
alir_baris = 2481;
(void)(({ int64_t *alir_p146 = &(((((u_lp_slot[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]))))); int64_t alir_v146 = (((((u_s))))); *alir_p146 = alir_v146; (void)0; }));
alir_baris = 2482;
(void)(({ int64_t *alir_p147 = &(((((u_lp_bound[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))]))))); int64_t alir_v147 = (((((u_bs))))); *alir_p147 = alir_v147; (void)0; }));
alir_baris = 2483;
(void)(({ int64_t *alir_p148 = &(((((u_lp_start[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))]))))); int64_t alir_v148 = (((((u_start))))); *alir_p148 = alir_v148; (void)0; }));
alir_baris = 2484;
(void)(({ int64_t *alir_p149 = &(((((u_lp_limit[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))]))))); int64_t alir_v149 = (((((u_limit))))); *alir_p149 = alir_v149; (void)0; }));
alir_baris = 2485;
(void)(({ int64_t *alir_p150 = &(((((u_lp_desc[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]))))); int64_t alir_v150 = (((((u_desc))))); *alir_p150 = alir_v150; (void)0; }));
alir_baris = 2486;
if ((alir_baris = 2486, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_v, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 2487;
(void)(({ int64_t *alir_p151 = &(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]))))); int64_t alir_v151 = (((((1LL))))); *alir_p151 = alir_v151; (void)0; }));
} else {
alir_baris = 2489;
(void)(({ int64_t *alir_p152 = &(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]))))); int64_t alir_v152 = (((((0LL))))); *alir_p152 = alir_v152; (void)0; }));
}
alir_baris = 2491;
(void)(({ int64_t *alir_p153 = &(((((u_lp_on[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]))))); int64_t alir_v153 = (((((1LL))))); *alir_p153 = alir_v153; (void)0; }));
alir_baris = 2492;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)0, 1LL))))));
alir_baris = 2493;
return ((((1LL))));
    return 0;
}

int64_t u_guard_take(int64_t u_p) {
    (void)u_p;
alir_baris = 2497;
int64_t u_op = 0;
alir_baris = 2498;
int64_t u_val = 0;
alir_baris = 2499;
if ((alir_baris = 2499, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2500;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2502;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2503;
if ((alir_baris = 2503, ((((u_op) != (9LL)) && ((u_op) != (10LL)) && ((u_op) != (11LL)) && ((u_op) != (12LL)))))) {
alir_baris = 2504;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2506;
if ((alir_baris = 2506, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL)))))) {
alir_baris = 2507;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2509;
(void)(((((u_val)))) = ((((u_tval[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 2510;
if ((alir_baris = 2510, ((((u_val < 0LL))) || (((u_val > 1000000000LL)))))) {
alir_baris = 2511;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2513;
if ((alir_baris = 2513, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (15LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_p, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 2514;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}
alir_baris = 2516;
if ((alir_baris = 2516, ((((u_gd_any) == (0LL)))))) {
alir_baris = 2517;
(void)(((((u_gd_any)))) = ((((1LL)))));
alir_baris = 2518;
(void)(((((u_gd_tok)))) = ((((u_p)))));
alir_baris = 2519;
(void)(((((u_gd_lo)))) = ((((alir_addsub(0LL, (int64_t)1, 1000000000LL))))));
alir_baris = 2520;
(void)(((((u_gd_hi)))) = ((((1000000000LL)))));
} else if ((alir_baris = 2521, ((({ int64_t alir_e154_0 = (int64_t)(intptr_t)((u_token_text_equal(((((u_p)))), ((((u_gd_tok))))))); int64_t alir_e154_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e154_r = (alir_e154_0  == alir_e154_1); alir_e154_r; }))))) {
alir_baris = 2522;
return ((((alir_addsub(0LL, (int64_t)1, 1LL)))));
}

alir_baris = 2524;
if ((alir_baris = 2524, ((((u_op) == (9LL)))))) {
alir_baris = 2525;
if ((alir_baris = 2525, ((((alir_addsub(u_val, (int64_t)1, 1LL) < u_gd_hi)))))) {
alir_baris = 2526;
(void)(((((u_gd_hi)))) = ((((alir_addsub(u_val, (int64_t)1, 1LL))))));
}
} else if ((alir_baris = 2528, ((((u_op) == (11LL)))))) {
alir_baris = 2529;
if ((alir_baris = 2529, ((((u_val < u_gd_hi)))))) {
alir_baris = 2530;
(void)(((((u_gd_hi)))) = ((((u_val)))));
}
} else if ((alir_baris = 2532, ((((u_op) == (10LL)))))) {
alir_baris = 2533;
if ((alir_baris = 2533, ((((alir_addsub(u_val, (int64_t)0, 1LL) > u_gd_lo)))))) {
alir_baris = 2534;
(void)(((((u_gd_lo)))) = ((((alir_addsub(u_val, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 2536, ((((u_val > u_gd_lo)))))) {
alir_baris = 2537;
(void)(((((u_gd_lo)))) = ((((u_val)))));
}



alir_baris = 2539;
return ((((alir_addsub(u_p, (int64_t)0, 3LL)))));
    return 0;
}

int64_t u_cond_has_top_or(int64_t u_start) {
    (void)u_start;
alir_baris = 2543;
int64_t u_q = 0;
alir_baris = 2544;
int64_t u_depth = 0;
alir_baris = 2545;
(void)(((((u_q)))) = ((((u_start)))));
alir_baris = 2546;
(void)(((((u_depth)))) = ((((1LL)))));
alir_baris = 2547;
while ((alir_baris = 2547, ((((u_q < u_tcount)) && ((u_depth > 0LL)))))) {
alir_baris = 2548;
if ((alir_baris = 2548, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 2549;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2550, ((((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2551;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
alir_baris = 2552;
if ((alir_baris = 2552, ((((u_depth) == (0LL)))))) {
alir_baris = 2553;
return ((((0LL))));
}
} else if ((alir_baris = 2555, ((((u_depth) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_q))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (16LL)))))) {
alir_baris = 2556;
return ((((1LL))));
}


alir_baris = 2558;
(void)(((((u_q)))) = ((((alir_addsub(u_q, (int64_t)0, 1LL))))));
}
alir_baris = 2560;
return ((((1LL))));
    return 0;
}

int64_t u_lp_guard_push(void) {
alir_baris = 2564;
int64_t u_p = 0;
alir_baris = 2565;
int64_t u_n = 0;
alir_baris = 2566;
(void)(((((u_p)))) = ((((alir_addsub(u_tpos, (int64_t)0, 2LL))))));
alir_baris = 2567;
(void)(((((u_gd_any)))) = ((((0LL)))));
alir_baris = 2568;
(void)(((((u_gd_tok)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2569;
(void)(((((u_gd_lo)))) = ((((0LL)))));
alir_baris = 2570;
(void)(((((u_gd_hi)))) = ((((0LL)))));
alir_baris = 2571;
(void)(((((u_n)))) = ((((u_guard_take(((((u_p))))))))));
alir_baris = 2572;
if ((alir_baris = 2572, ((((u_n >= 0LL)))))) {
alir_baris = 2573;
(void)(((((u_p)))) = ((((u_n)))));
alir_baris = 2574;
if ((alir_baris = 2574, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 2575;
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2576;
if ((alir_baris = 2576, ((((u_n >= 0LL)))))) {
alir_baris = 2577;
(void)(((((u_p)))) = ((((u_n)))));
alir_baris = 2578;
if ((alir_baris = 2578, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 2579;
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
alir_baris = 2580;
if ((alir_baris = 2580, ((((u_n >= 0LL)))))) {
alir_baris = 2581;
(void)(((((u_p)))) = ((((u_n)))));
alir_baris = 2582;
if ((alir_baris = 2582, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 2583;
(void)(((((u_n)))) = ((((u_guard_take(((((alir_addsub(u_p, (int64_t)0, 1LL)))))))))));
}
}
}
}
}
}
alir_baris = 2590;
if ((alir_baris = 2590, ((({ int64_t alir_e155_0 = (int64_t)(intptr_t)((u_cond_has_top_or(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))))); int64_t alir_e155_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e155_r = (alir_e155_0  == alir_e155_1); alir_e155_r; }))))) {
alir_baris = 2591;
return ((((0LL))));
}
alir_baris = 2593;
if ((alir_baris = 2593, ((((u_gd_any) == (1LL)) && ((u_gd_lo >= 0LL)) && ((u_gd_hi >= u_gd_lo)) && ((u_gd_hi <= 1000000000LL)) && ((u_lp_count < 64LL)))))) {
alir_baris = 2594;
(void)(({ int64_t *alir_p156 = &(((((u_lp_slot[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]))))); int64_t alir_v156 = (((((u_rng_slot(((((u_gd_tok)))))))))); *alir_p156 = alir_v156; (void)0; }));
alir_baris = 2595;
(void)(({ int64_t *alir_p157 = &(((((u_lp_bound[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_bound)/sizeof(u_lp_bound[0])))]))))); int64_t alir_v157 = (((((alir_addsub(0LL, (int64_t)1, 1LL)))))); *alir_p157 = alir_v157; (void)0; }));
alir_baris = 2596;
(void)(({ int64_t *alir_p158 = &(((((u_lp_start[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_start)/sizeof(u_lp_start[0])))]))))); int64_t alir_v158 = (((((u_gd_lo))))); *alir_p158 = alir_v158; (void)0; }));
alir_baris = 2597;
(void)(({ int64_t *alir_p159 = &(((((u_lp_limit[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))]))))); int64_t alir_v159 = (((((u_gd_hi))))); *alir_p159 = alir_v159; (void)0; }));
alir_baris = 2598;
(void)(({ int64_t *alir_p160 = &(((((u_lp_le[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]))))); int64_t alir_v160 = (((((1LL))))); *alir_p160 = alir_v160; (void)0; }));
alir_baris = 2599;
(void)(({ int64_t *alir_p161 = &(((((u_lp_desc[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]))))); int64_t alir_v161 = (((((0LL))))); *alir_p161 = alir_v161; (void)0; }));
alir_baris = 2600;
(void)(({ int64_t *alir_p162 = &(((((u_lp_on[alir_idx((int64_t)(((((u_lp_count))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]))))); int64_t alir_v162 = (((((1LL))))); *alir_p162 = alir_v162; (void)0; }));
alir_baris = 2601;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)0, 1LL))))));
alir_baris = 2602;
return ((((1LL))));
}
alir_baris = 2604;
return ((((0LL))));
    return 0;
}

int64_t u_advance(void) {
alir_baris = 2608;
int64_t u_k = 0;
alir_baris = 2609;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2610;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 2611;
return ((((u_k))));
    return 0;
}

int64_t u_expect(int64_t u_kind) {
    (void)u_kind;
alir_baris = 2615;
if ((alir_baris = 2615, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (u_kind)))))) {
alir_baris = 2616;
(void)(((((u_fail(((((((int64_t)(intptr_t)"syntax error\n")))))))))));
}
alir_baris = 2618;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 2619;
return ((((0LL))));
    return 0;
}

int64_t u_scan_call(int64_t u_start) {
    (void)u_start;
alir_baris = 2623;
int64_t u_p = 0;
alir_baris = 2624;
int64_t u_depth = 0;
alir_baris = 2625;
int64_t u_argc = 0;
alir_baris = 2626;
int64_t u_arg_start = 0;
alir_baris = 2627;
int64_t u_k = 0;
alir_baris = 2628;
int64_t u_done = 0;
alir_baris = 2629;
(void)(((((u_scan_argc)))) = ((((0LL)))));
alir_baris = 2630;
(void)(((((u_scan_any)))) = ((((0LL)))));
alir_baris = 2631;
if ((alir_baris = 2631, ((((u_tkind[alir_idx((int64_t)(((((u_start))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 2632;
return ((((0LL))));
}
alir_baris = 2634;
(void)(((((u_p)))) = ((((u_start)))));
alir_baris = 2635;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 2636;
(void)(((((u_argc)))) = ((((0LL)))));
alir_baris = 2637;
(void)(((((u_arg_start)))) = ((((u_start)))));
alir_baris = 2638;
(void)(((((u_done)))) = ((((0LL)))));
alir_baris = 2639;
while ((alir_baris = 2639, ((((u_done) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 2640;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 2641;
if ((alir_baris = 2641, ((((u_k) == (18LL))) || (((u_k) == (22LL))) || (((u_k) == (20LL)))))) {
alir_baris = 2642;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if ((alir_baris = 2643, ((((u_k) == (23LL))) || (((u_k) == (21LL)))))) {
alir_baris = 2644;
if ((alir_baris = 2644, ((((u_depth > 0LL)))))) {
alir_baris = 2645;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
} else {
alir_baris = 2647;
(void)(((((u_done)))) = ((((1LL)))));
alir_baris = 2648;
(void)(((((u_argc)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
} else if ((alir_baris = 2650, ((((u_k) == (19LL)))))) {
alir_baris = 2651;
if ((alir_baris = 2651, ((((u_depth) == (0LL)))))) {
alir_baris = 2652;
if ((alir_baris = 2652, ((((u_argc < 64LL)))))) {
alir_baris = 2653;
(void)(({ int64_t *alir_p163 = &(((((u_scan_s[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))]))))); int64_t alir_v163 = (((((u_arg_start))))); *alir_p163 = alir_v163; (void)0; }));
alir_baris = 2654;
(void)(({ int64_t *alir_p164 = &(((((u_scan_e[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))]))))); int64_t alir_v164 = (((((u_p))))); *alir_p164 = alir_v164; (void)0; }));
alir_baris = 2655;
if ((alir_baris = 2655, ((({ int64_t alir_e165_0 = (int64_t)(intptr_t)((u_span_has_call(((((u_arg_start)))), ((((u_p))))))); int64_t alir_e165_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e165_r = (alir_e165_0  == alir_e165_1); alir_e165_r; }))))) {
alir_baris = 2656;
(void)(((((u_scan_any)))) = ((((1LL)))));
}
}
alir_baris = 2659;
(void)(((((u_argc)))) = ((((alir_addsub(u_argc, (int64_t)0, 1LL))))));
alir_baris = 2660;
(void)(((((u_done)))) = ((((1LL)))));
} else {
alir_baris = 2662;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
} else if ((alir_baris = 2664, ((((u_k) == (24LL)) && ((u_depth) == (0LL)))))) {
alir_baris = 2665;
if ((alir_baris = 2665, ((((u_argc < 64LL)))))) {
alir_baris = 2666;
(void)(({ int64_t *alir_p166 = &(((((u_scan_s[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))]))))); int64_t alir_v166 = (((((u_arg_start))))); *alir_p166 = alir_v166; (void)0; }));
alir_baris = 2667;
(void)(({ int64_t *alir_p167 = &(((((u_scan_e[alir_idx((int64_t)(((((u_argc))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))]))))); int64_t alir_v167 = (((((u_p))))); *alir_p167 = alir_v167; (void)0; }));
alir_baris = 2668;
if ((alir_baris = 2668, ((({ int64_t alir_e168_0 = (int64_t)(intptr_t)((u_span_has_call(((((u_arg_start)))), ((((u_p))))))); int64_t alir_e168_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e168_r = (alir_e168_0  == alir_e168_1); alir_e168_r; }))))) {
alir_baris = 2669;
(void)(((((u_scan_any)))) = ((((1LL)))));
}
}
alir_baris = 2672;
(void)(((((u_argc)))) = ((((alir_addsub(u_argc, (int64_t)0, 1LL))))));
alir_baris = 2673;
(void)(((((u_arg_start)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}



alir_baris = 2675;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 2677;
if ((alir_baris = 2677, ((((u_done) == (0LL))) || (((u_argc > 64LL)))))) {
alir_baris = 2678;
(void)(((((u_scan_argc)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 2679;
return ((((0LL))));
}
alir_baris = 2681;
(void)(((((u_scan_argc)))) = ((((u_argc)))));
alir_baris = 2682;
return ((((0LL))));
    return 0;
}

int64_t u_emit_call(int64_t u_idx) {
    (void)u_idx;
alir_baris = 2686;
int64_t u_start = 0;
alir_baris = 2687;
int64_t u_argc = 0;
alir_baris = 2688;
int64_t u_base = 0;
alir_baris = 2689;
int64_t u_i = 0;
alir_baris = 2690;
int64_t u_tid = 0;
alir_baris = 2691;
int64_t u_entry_top = 0;
alir_baris = 2692;
int64_t u_ty = 0;
alir_baris = 2693;
int64_t u_expr_base = 0;
alir_baris = 2694;
int64_t u_expr_len = 0;
alir_baris = 2695;
int64_t u_expr_name = 0;
alir_baris = 2696;
int64_t u_expr_end = 0;
alir_baris = 2697;
(void)(((((u_start)))) = ((((u_tpos)))));
alir_baris = 2698;
(void)(((((u_scan_call(((((u_start))))))))));
alir_baris = 2699;
(void)(((((u_argc)))) = ((((u_scan_argc)))));
alir_baris = 2700;
if ((alir_baris = 2700, ((((u_argc < 2LL))) || (((u_scan_any) == (0LL)))))) {
alir_baris = 2701;
return ((((u_emit_call_body(((((u_idx)))))))));
}
alir_baris = 2703;
(void)(((((u_base)))) = ((((u_arg_sp)))));
alir_baris = 2704;
if ((alir_baris = 2704, ((((alir_addsub(u_base, (int64_t)0, u_argc) > 8192LL)))))) {
alir_baris = 2705;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
alir_baris = 2707;
(void)(((((u_arg_sp)))) = ((((alir_addsub(u_base, (int64_t)0, u_argc))))));
alir_baris = 2708;
(void)(((((u_tid)))) = ((((u_seq_id)))));
alir_baris = 2709;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 2710;
if ((alir_baris = 2710, (((({ int64_t alir_c169_0 = (u_fn_slot(((((u_idx)))))); int64_t alir_c169_1 = (0LL); (alir_c169_0  >= alir_c169_1); })))))) {
alir_baris = 2711;
(void)(((((u_rng_clear())))));
alir_baris = 2712;
(void)(((((u_lp_invalidate())))));
}
alir_baris = 2714;
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
alir_baris = 2715;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 2716;
while ((alir_baris = 2716, ((((u_i < u_argc)))))) {
alir_baris = 2717;
(void)(({ int64_t *alir_p170 = &(((((u_arg_spos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))]))))); int64_t alir_v170 = (((((u_scan_s[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_scan_s)/sizeof(u_scan_s[0])))]))))); *alir_p170 = alir_v170; (void)0; }));
alir_baris = 2718;
(void)(({ int64_t *alir_p171 = &(((((u_arg_epos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))]))))); int64_t alir_v171 = (((((u_scan_e[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_scan_e)/sizeof(u_scan_e[0])))]))))); *alir_p171 = alir_v171; (void)0; }));
alir_baris = 2719;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 2721;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ ")))))))))));
alir_baris = 2722;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 2723;
while ((alir_baris = 2723, ((((u_i < u_argc)))))) {
alir_baris = 2724;
(void)(((((u_tpos)))) = ((((u_arg_spos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))])))));
alir_baris = 2725;
(void)(((((u_cap_push())))));
alir_baris = 2726;
(void)(((((u_emit_expr())))));
alir_baris = 2727;
(void)(((((u_cap_pop())))));
alir_baris = 2728;
(void)(((((u_ty)))) = ((((u_last_type)))));
alir_baris = 2729;
(void)(((((u_expr_base)))) = ((((u_cap_last_base)))));
alir_baris = 2730;
(void)(((((u_expr_len)))) = ((((u_cap_last_len)))));
alir_baris = 2731;
(void)(((((u_expr_name)))) = ((((u_last_expr_name)))));
alir_baris = 2732;
(void)(((((u_expr_end)))) = ((((u_tpos)))));
alir_baris = 2733;
if ((alir_baris = 2733, ((({ int64_t alir_e172_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e172_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e172_r = (alir_e172_0  == alir_e172_1); alir_e172_r; }))))) {
alir_baris = 2734;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 2735;
(void)(((((u_outs(((((((int64_t)(intptr_t)" alir_q")))))))))));
alir_baris = 2736;
(void)(((((u_outnum(((((u_tid))))))))));
alir_baris = 2737;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 2738;
(void)(((((u_outnum(((((u_i))))))))));
alir_baris = 2739;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 2740;
(void)(((((u_cap_emit(((((u_expr_base)))), ((((u_expr_len))))))))));
alir_baris = 2741;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; ")))))))))));
}
alir_baris = 2743;
(void)(({ int64_t *alir_p173 = &(((((u_arg_base[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_base)/sizeof(u_arg_base[0])))]))))); int64_t alir_v173 = (((((u_expr_base))))); *alir_p173 = alir_v173; (void)0; }));
alir_baris = 2744;
(void)(({ int64_t *alir_p174 = &(((((u_arg_len[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_len)/sizeof(u_arg_len[0])))]))))); int64_t alir_v174 = (((((u_expr_len))))); *alir_p174 = alir_v174; (void)0; }));
alir_baris = 2745;
(void)(({ int64_t *alir_p175 = &(((((u_arg_ty[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))]))))); int64_t alir_v175 = (((((u_ty))))); *alir_p175 = alir_v175; (void)0; }));
alir_baris = 2746;
(void)(({ int64_t *alir_p176 = &(((((u_arg_name[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_name)/sizeof(u_arg_name[0])))]))))); int64_t alir_v176 = (((((u_expr_name))))); *alir_p176 = alir_v176; (void)0; }));
alir_baris = 2747;
(void)(({ int64_t *alir_p177 = &(((((u_arg_epos[alir_idx((int64_t)(((((alir_addsub(u_base, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))]))))); int64_t alir_v177 = (((((u_expr_end))))); *alir_p177 = alir_v177; (void)0; }));
alir_baris = 2748;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 2749;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 2751;
(void)(((((u_replay_base)))) = ((((u_base)))));
alir_baris = 2752;
(void)(((((u_replay_count)))) = ((((u_argc)))));
alir_baris = 2753;
(void)(((((u_replay_id)))) = ((((u_tid)))));
alir_baris = 2754;
(void)(((((u_replay_active)))) = ((((1LL)))));
alir_baris = 2755;
(void)(((((u_tpos)))) = ((((u_start)))));
alir_baris = 2756;
(void)(((((u_emit_call_body(((((u_idx))))))))));
alir_baris = 2757;
(void)(((((u_replay_active)))) = ((((0LL)))));
alir_baris = 2758;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
alir_baris = 2759;
(void)(((((u_arg_sp)))) = ((((u_base)))));
alir_baris = 2760;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 2761;
return ((((0LL))));
    return 0;
}

int64_t u_emit_call_body(int64_t u_idx) {
    (void)u_idx;
alir_baris = 2765;
int64_t u_arr_name = 0;
alir_baris = 2766;
int64_t u_slot = 0;
alir_baris = 2767;
int64_t u_argn = 0;
alir_baris = 2768;
if ((alir_baris = 2768, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak")))))))))))) {
alir_baris = 2769;
(void)(((((u_outs(((((((int64_t)(intptr_t)"printf(\"%lld\\n\", (long long)(")))))))))));
alir_baris = 2770;
(void)(((((u_emit_expr())))));
alir_baris = 2771;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"cetak expects int\n")))))))))));
alir_baris = 2772;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2773;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2774;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2775;
return ((((0LL))));
}
alir_baris = 2777;
if ((alir_baris = 2777, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"cetak_teks")))))))))))) {
alir_baris = 2778;
(void)(((((u_outs(((((((int64_t)(intptr_t)"printf(\"%s\\n\", alir_teks_check((const char *)(intptr_t)(")))))))))));
alir_baris = 2779;
(void)(((((u_emit_expr())))));
alir_baris = 2780;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"cetak_teks expects teks\n")))))))))));
alir_baris = 2781;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2782;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"cetak_teks\"))")))))))))));
alir_baris = 2783;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2784;
return ((((0LL))));
}
alir_baris = 2786;
if ((alir_baris = 2786, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_teks")))))))))))) {
alir_baris = 2787;
(void)(((((u_outs(((((((int64_t)(intptr_t)"fputs(alir_teks_check((const char *)(intptr_t)(")))))))))));
alir_baris = 2788;
(void)(((((u_emit_expr())))));
alir_baris = 2789;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"tulis_teks expects teks\n")))))))))));
alir_baris = 2790;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2791;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"tulis_teks\"), stdout)")))))))))));
alir_baris = 2792;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2793;
return ((((0LL))));
}
alir_baris = 2795;
if ((alir_baris = 2795, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat")))))))))))) {
alir_baris = 2796;
(void)(((((u_outs(((((((int64_t)(intptr_t)"fputs(alir_teks_check((const char *)(intptr_t)(")))))))))));
alir_baris = 2797;
(void)(((((u_emit_expr())))));
alir_baris = 2798;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"tulis_galat expects teks\n")))))))))));
alir_baris = 2799;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2800;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), \"tulis_galat\"), stderr)")))))))))));
alir_baris = 2801;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2802;
return ((((0LL))));
}
alir_baris = 2804;
if ((alir_baris = 2804, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_galat_int")))))))))))) {
alir_baris = 2805;
(void)(((((u_outs(((((((int64_t)(intptr_t)"fprintf(stderr, \"%lld\", (long long)(")))))))))));
alir_baris = 2806;
(void)(((((u_emit_expr())))));
alir_baris = 2807;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_galat_int expects int\n")))))))))));
alir_baris = 2808;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2809;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2810;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2811;
return ((((0LL))));
}
alir_baris = 2813;
if ((alir_baris = 2813, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_byte")))))))))))) {
alir_baris = 2814;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_tulis_byte((int64_t)(")))))))))));
alir_baris = 2815;
(void)(((((u_emit_expr())))));
alir_baris = 2816;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_byte expects int\n")))))))))));
alir_baris = 2817;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2818;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2819;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2820;
return ((((0LL))));
}
alir_baris = 2822;
if ((alir_baris = 2822, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"panjang")))))))))))) {
alir_baris = 2823;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_panjang((const char *)(intptr_t)(")))))))))));
alir_baris = 2824;
(void)(((((u_emit_expr())))));
alir_baris = 2825;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"panjang expects teks\n")))))))))));
alir_baris = 2826;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2827;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2828;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2829;
return ((((0LL))));
}
alir_baris = 2831;
if ((alir_baris = 2831, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"byte_teks")))))))))))) {
alir_baris = 2832;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_byte_teks((const char *)(intptr_t)(")))))))))));
alir_baris = 2833;
(void)(((((u_emit_expr())))));
alir_baris = 2834;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"byte_teks expects teks\n")))))))))));
alir_baris = 2835;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2836;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
alir_baris = 2837;
(void)(((((u_emit_expr())))));
alir_baris = 2838;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"byte_teks index must be int\n")))))))))));
alir_baris = 2839;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2840;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2841;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2842;
return ((((0LL))));
}
alir_baris = 2844;
if ((alir_baris = 2844, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_eq")))))))))))) {
alir_baris = 2845;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)(")))))))))));
alir_baris = 2846;
(void)(((((u_emit_expr())))));
alir_baris = 2847;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_eq expects teks\n")))))))))));
alir_baris = 2848;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2849;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
alir_baris = 2850;
(void)(((((u_emit_expr())))));
alir_baris = 2851;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_eq expects teks\n")))))))))));
alir_baris = 2852;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2853;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2854;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 2855;
return ((((0LL))));
}
alir_baris = 2857;
if ((alir_baris = 2857, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"keluar")))))))))))) {
alir_baris = 2858;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_keluar((int64_t)(")))))))))));
alir_baris = 2859;
(void)(((((u_emit_expr())))));
alir_baris = 2860;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"keluar expects int\n")))))))))));
alir_baris = 2861;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2862;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2863;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2864;
return ((((0LL))));
}
alir_baris = 2866;
if ((alir_baris = 2866, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alokasi_teks")))))))))))) {
alir_baris = 2867;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_alokasi_teks((int64_t)(")))))))))));
alir_baris = 2868;
(void)(((((u_emit_expr())))));
alir_baris = 2869;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"alokasi_teks expects int\n")))))))))));
alir_baris = 2870;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2871;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2872;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2873;
return ((((0LL))));
}
alir_baris = 2875;
if ((alir_baris = 2875, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_salin")))))))))))) {
alir_baris = 2876;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_salin((const char *)(intptr_t)(")))))))))));
alir_baris = 2877;
(void)(((((u_emit_expr())))));
alir_baris = 2878;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_salin expects teks\n")))))))))));
alir_baris = 2879;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2880;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2881;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2882;
return ((((0LL))));
}
alir_baris = 2884;
if ((alir_baris = 2884, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_gabung")))))))))))) {
alir_baris = 2885;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_gabung((const char *)(intptr_t)(")))))))))));
alir_baris = 2886;
(void)(((((u_emit_expr())))));
alir_baris = 2887;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_gabung expects teks\n")))))))))));
alir_baris = 2888;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2889;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
alir_baris = 2890;
(void)(((((u_emit_expr())))));
alir_baris = 2891;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"teks_gabung expects teks\n")))))))))));
alir_baris = 2892;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2893;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2894;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 2895;
return ((((0LL))));
}
alir_baris = 2897;
if ((alir_baris = 2897, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas_teks")))))))))))) {
alir_baris = 2898;
if ((alir_baris = 2898, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2899;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas_teks needs a text variable\n")))))))))));
}
alir_baris = 2901;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_bebas_teks(&(")))))))))));
alir_baris = 2902;
(void)(((((u_emit_expr())))));
alir_baris = 2903;
if ((alir_baris = 2903, ((((u_last_expr_name < 0LL)))))) {
alir_baris = 2904;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas_teks needs a text variable\n")))))))))));
}
alir_baris = 2906;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"bebas_teks expects teks\n")))))))))));
alir_baris = 2907;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2908;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2909;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2910;
return ((((0LL))));
}
alir_baris = 2912;
if ((alir_baris = 2912, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"alok")))))))))))) {
alir_baris = 2913;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_alok((int64_t)(")))))))))));
alir_baris = 2914;
(void)(((((u_emit_expr())))));
alir_baris = 2915;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"alok expects int\n")))))))))));
alir_baris = 2916;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2917;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2918;
(void)(((((u_last_type)))) = ((((5LL)))));
alir_baris = 2919;
return ((((0LL))));
}
alir_baris = 2921;
if ((alir_baris = 2921, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"bebas")))))))))))) {
alir_baris = 2922;
if ((alir_baris = 2922, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 2923;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas needs a pointer variable\n")))))))))));
}
alir_baris = 2925;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_bebas(&(")))))))))));
alir_baris = 2926;
(void)(((((u_emit_expr())))));
alir_baris = 2927;
if ((alir_baris = 2927, ((((u_last_expr_name < 0LL)))))) {
alir_baris = 2928;
(void)(((((u_fail(((((((int64_t)(intptr_t)"bebas needs a pointer variable\n")))))))))));
}
alir_baris = 2930;
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"bebas expects ptr\n")))))))))));
alir_baris = 2931;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2932;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2933;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2934;
return ((((0LL))));
}
alir_baris = 2936;
if ((alir_baris = 2936, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_set")))))))))))) {
alir_baris = 2937;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ptr_set(")))))))))));
alir_baris = 2938;
(void)(((((u_emit_expr())))));
alir_baris = 2939;
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"ptr_set expects ptr\n")))))))))));
alir_baris = 2940;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2941;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2942;
(void)(((((u_emit_expr())))));
alir_baris = 2943;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_set offset must be int\n")))))))))));
alir_baris = 2944;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2945;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
alir_baris = 2946;
(void)(((((u_emit_expr())))));
alir_baris = 2947;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_set value must be int\n")))))))))));
alir_baris = 2948;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2949;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2950;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2951;
return ((((0LL))));
}
alir_baris = 2953;
if ((alir_baris = 2953, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_baru")))))))))))) {
alir_baris = 2954;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_baru(")))))))))));
alir_baris = 2955;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2956;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 2957;
(void)(((((u_last_type)))) = ((((6LL)))));
alir_baris = 2958;
return ((((0LL))));
}
alir_baris = 2960;
if ((alir_baris = 2960, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_panjang")))))))))))) {
alir_baris = 2961;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_panjang(")))))))))));
alir_baris = 2962;
(void)(((((u_emit_expr())))));
alir_baris = 2963;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_panjang expects daftar_int\n")))))))))));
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
if ((alir_baris = 2969, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ambil")))))))))))) {
alir_baris = 2970;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_ambil(")))))))))));
alir_baris = 2971;
(void)(((((u_emit_expr())))));
alir_baris = 2972;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_ambil expects daftar_int\n")))))))))));
alir_baris = 2973;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2974;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2975;
(void)(((((u_emit_expr())))));
alir_baris = 2976;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ambil index must be int\n")))))))))));
alir_baris = 2977;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2978;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2979;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2980;
return ((((0LL))));
}
alir_baris = 2982;
if ((alir_baris = 2982, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_dorong")))))))))))) {
alir_baris = 2983;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_dorong(")))))))))));
alir_baris = 2984;
(void)(((((u_emit_expr())))));
alir_baris = 2985;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_dorong expects daftar_int\n")))))))))));
alir_baris = 2986;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 2987;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 2988;
(void)(((((u_emit_expr())))));
alir_baris = 2989;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_dorong value must be int\n")))))))))));
alir_baris = 2990;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 2991;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 2992;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 2993;
return ((((0LL))));
}
alir_baris = 2995;
if ((alir_baris = 2995, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_ubah")))))))))))) {
alir_baris = 2996;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_ubah(")))))))))));
alir_baris = 2997;
(void)(((((u_emit_expr())))));
alir_baris = 2998;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_ubah expects daftar_int\n")))))))))));
alir_baris = 2999;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3000;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 3001;
(void)(((((u_emit_expr())))));
alir_baris = 3002;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ubah index must be int\n")))))))))));
alir_baris = 3003;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3004;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(")))))))))));
alir_baris = 3005;
(void)(((((u_emit_expr())))));
alir_baris = 3006;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"daftar_ubah value must be int\n")))))))))));
alir_baris = 3007;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3008;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 3009;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3010;
return ((((0LL))));
}
alir_baris = 3012;
if ((alir_baris = 3012, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"daftar_bebas")))))))))))) {
alir_baris = 3013;
if ((alir_baris = 3013, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 3014;
(void)(((((u_fail(((((((int64_t)(intptr_t)"daftar_bebas needs a daftar_int variable\n")))))))))));
}
alir_baris = 3016;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_daftar_bebas(&(")))))))))));
alir_baris = 3017;
(void)(((((u_emit_expr())))));
alir_baris = 3018;
if ((alir_baris = 3018, ((((u_last_expr_name < 0LL)))))) {
alir_baris = 3019;
(void)(((((u_fail(((((((int64_t)(intptr_t)"daftar_bebas needs a daftar_int variable\n")))))))))));
}
alir_baris = 3021;
(void)(((((u_need_daftar(((((((int64_t)(intptr_t)"daftar_bebas expects daftar_int\n")))))))))));
alir_baris = 3022;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3023;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 3024;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3025;
return ((((0LL))));
}
alir_baris = 3027;
if ((alir_baris = 3027, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"ptr_byte")))))))))))) {
alir_baris = 3028;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ptr_byte(")))))))))));
alir_baris = 3029;
(void)(((((u_emit_expr())))));
alir_baris = 3030;
(void)(((((u_need_ptr(((((((int64_t)(intptr_t)"ptr_byte expects ptr\n")))))))))));
alir_baris = 3031;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3032;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(")))))))))));
alir_baris = 3033;
(void)(((((u_emit_expr())))));
alir_baris = 3034;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"ptr_byte offset must be int\n")))))))))));
alir_baris = 3035;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3036;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 3037;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3038;
return ((((0LL))));
}
alir_baris = 3040;
if ((alir_baris = 3040, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"teks_dari_arr")))))))))))) {
alir_baris = 3041;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(intptr_t)alir_teks_dari_arr(")))))))))));
alir_baris = 3042;
(void)(((((u_emit_expr())))));
alir_baris = 3043;
(void)(((((u_need_array(((((((int64_t)(intptr_t)"teks_dari_arr needs an array variable\n")))))))))));
alir_baris = 3044;
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
alir_baris = 3045;
if ((alir_baris = 3045, ((((u_arr_name < 0LL)))))) {
alir_baris = 3046;
(void)(((((u_fail(((((((int64_t)(intptr_t)"teks_dari_arr needs an array name\n")))))))))));
}
alir_baris = 3048;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3049;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3050;
(void)(((((u_emit_expr())))));
alir_baris = 3051;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"teks_dari_arr start must be int\n")))))))))));
alir_baris = 3052;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3053;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3054;
(void)(((((u_emit_expr())))));
alir_baris = 3055;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"teks_dari_arr length must be int\n")))))))))));
alir_baris = 3056;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
alir_baris = 3057;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 3058;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 3059;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 3060;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0])))")))))))))));
alir_baris = 3061;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3062;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 3063;
return ((((0LL))));
}
alir_baris = 3065;
if ((alir_baris = 3065, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"argc")))))))))))) {
alir_baris = 3066;
(void)(((((u_uses_arg)))) = ((((1LL)))));
alir_baris = 3067;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_argc")))))))))));
alir_baris = 3068;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3069;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3070;
return ((((0LL))));
}
alir_baris = 3072;
if ((alir_baris = 3072, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"arg")))))))))))) {
alir_baris = 3073;
(void)(((((u_uses_arg)))) = ((((1LL)))));
alir_baris = 3074;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_arg((int64_t)(")))))))))));
alir_baris = 3075;
(void)(((((u_emit_expr())))));
alir_baris = 3076;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arg expects int\n")))))))))));
alir_baris = 3077;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3078;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
alir_baris = 3079;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 3080;
return ((((0LL))));
}
alir_baris = 3082;
if ((alir_baris = 3082, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"baca_file")))))))))))) {
alir_baris = 3083;
(void)(((((u_uses_baca)))) = ((((1LL)))));
alir_baris = 3084;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_baca_file(")))))))))));
alir_baris = 3085;
(void)(((((u_emit_expr())))));
alir_baris = 3086;
(void)(((((u_need_teks(((((((int64_t)(intptr_t)"baca_file path must be teks\n")))))))))));
alir_baris = 3087;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3088;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3089;
(void)(((((u_emit_expr())))));
alir_baris = 3090;
(void)(((((u_need_array(((((((int64_t)(intptr_t)"baca_file needs an array variable\n")))))))))));
alir_baris = 3091;
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
alir_baris = 3092;
if ((alir_baris = 3092, ((((u_arr_name < 0LL)))))) {
alir_baris = 3093;
(void)(((((u_fail(((((((int64_t)(intptr_t)"baca_file needs an array name\n")))))))))));
}
alir_baris = 3095;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3096;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3097;
(void)(((((u_emit_expr())))));
alir_baris = 3098;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"baca_file capacity must be int\n")))))))))));
alir_baris = 3099;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
alir_baris = 3100;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 3101;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 3102;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 3103;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0]))")))))))))));
alir_baris = 3104;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3105;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 3106;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3107;
return ((((0LL))));
}
alir_baris = 3109;
if ((alir_baris = 3109, ((((u_is_name(((((u_idx)))), ((((((int64_t)(intptr_t)"tulis_arr")))))))))))) {
alir_baris = 3110;
(void)(((((u_uses_tulis)))) = ((((1LL)))));
alir_baris = 3111;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_tulis_arr(")))))))))));
alir_baris = 3112;
(void)(((((u_emit_expr())))));
alir_baris = 3113;
(void)(((((u_need_array(((((((int64_t)(intptr_t)"tulis_arr needs an array variable\n")))))))))));
alir_baris = 3114;
(void)(((((u_arr_name)))) = ((((u_last_expr_name)))));
alir_baris = 3115;
if ((alir_baris = 3115, ((((u_arr_name < 0LL)))))) {
alir_baris = 3116;
(void)(((((u_fail(((((((int64_t)(intptr_t)"tulis_arr needs an array name\n")))))))))));
}
alir_baris = 3118;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3119;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3120;
(void)(((((u_emit_expr())))));
alir_baris = 3121;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_arr start must be int\n")))))))))));
alir_baris = 3122;
(void)(((((u_expect(((((24LL))))))))));
alir_baris = 3123;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3124;
(void)(((((u_emit_expr())))));
alir_baris = 3125;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"tulis_arr length must be int\n")))))))))));
alir_baris = 3126;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)(sizeof(")))))))))));
alir_baris = 3127;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 3128;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 3129;
(void)(((((u_outtok(((((u_arr_name))))))))));
alir_baris = 3130;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0]))")))))))))));
alir_baris = 3131;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3132;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 3133;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3134;
return ((((0LL))));
}
alir_baris = 3136;
(void)(((((u_slot)))) = ((((u_fn_slot(((((u_idx))))))))));
alir_baris = 3137;
if ((alir_baris = 3137, ((((u_slot < 0LL)))))) {
alir_baris = 3138;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown function\n")))))))))));
}
alir_baris = 3140;
(void)(((((u_rng_clear())))));
alir_baris = 3141;
(void)(((((u_lp_invalidate())))));
alir_baris = 3142;
if ((alir_baris = 3142, ((((u_fn_ext[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ext)/sizeof(u_fn_ext[0])))]) == (1LL)))))) {
alir_baris = 3143;
if ((alir_baris = 3143, ((((u_fn_ret[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))]) == (1LL)))))) {
alir_baris = 3144;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(int64_t)(int32_t)")))))))))));
}
alir_baris = 3146;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ext_")))))))))));
}
alir_baris = 3148;
(void)(((((u_outtok(((((u_idx))))))))));
alir_baris = 3149;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3150;
(void)(((((u_argn)))) = ((((0LL)))));
alir_baris = 3151;
if ((alir_baris = 3151, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 3152;
(void)(((((u_emit_expr())))));
alir_baris = 3153;
if ((alir_baris = 3153, ((((u_argn >= u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))))) {
alir_baris = 3154;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arguments\n")))))))))));
}
alir_baris = 3156;
if ((alir_baris = 3156, ((((u_last_type) != (u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_slot, (int64_t)0, 16LL), (int64_t)0, u_argn)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))])))))) {
alir_baris = 3157;
(void)(((((u_fail(((((((int64_t)(intptr_t)"argument type mismatch\n")))))))))));
}
alir_baris = 3159;
(void)(((((u_argn)))) = ((((alir_addsub(u_argn, (int64_t)0, 1LL))))));
alir_baris = 3160;
while ((alir_baris = 3160, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 3161;
(void)(((((u_advance())))));
alir_baris = 3162;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3163;
(void)(((((u_emit_expr())))));
alir_baris = 3164;
if ((alir_baris = 3164, ((((u_argn >= u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))))) {
alir_baris = 3165;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arguments\n")))))))))));
}
alir_baris = 3167;
if ((alir_baris = 3167, ((((u_last_type) != (u_fn_pt[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_slot, (int64_t)0, 16LL), (int64_t)0, u_argn)))))), (int64_t)(sizeof(u_fn_pt)/sizeof(u_fn_pt[0])))])))))) {
alir_baris = 3168;
(void)(((((u_fail(((((((int64_t)(intptr_t)"argument type mismatch\n")))))))))));
}
alir_baris = 3170;
(void)(((((u_argn)))) = ((((alir_addsub(u_argn, (int64_t)0, 1LL))))));
}
}
alir_baris = 3173;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3174;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3175;
if ((alir_baris = 3175, ((((u_argn) != (u_fn_np[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_np)/sizeof(u_fn_np[0])))])))))) {
alir_baris = 3176;
(void)(((((u_fail(((((((int64_t)(intptr_t)"wrong number of arguments\n")))))))))));
}
alir_baris = 3178;
(void)(((((u_last_type)))) = ((((u_fn_ret[alir_idx((int64_t)(((((u_slot))))), (int64_t)(sizeof(u_fn_ret)/sizeof(u_fn_ret[0])))])))));
alir_baris = 3179;
return ((((0LL))));
    return 0;
}

int64_t u_emit_primary(void) {
alir_baris = 3183;
int64_t u_k = 0;
alir_baris = 3184;
int64_t u_idx = 0;
alir_baris = 3185;
int64_t u_ty = 0;
alir_baris = 3186;
int64_t u_eid = 0;
alir_baris = 3187;
int64_t u_vslot = 0;
alir_baris = 3188;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3189;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3190;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3191;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 3192;
if ((alir_baris = 3192, ((((u_k) == (1LL)))))) {
alir_baris = 3193;
if ((alir_baris = 3193, ((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 3194;
(void)(((((u_fail(((((((int64_t)(intptr_t)"integer literal out of range\n")))))))))));
}
alir_baris = 3196;
(void)(((((u_outn(((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]))))))))));
alir_baris = 3197;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3198;
(void)(((((u_advance())))));
alir_baris = 3199;
return ((((0LL))));
}
alir_baris = 3201;
if ((alir_baris = 3201, ((((u_k) == (2LL)))))) {
alir_baris = 3202;
(void)(((((u_emit_string_at(((((u_tpos))))))))));
alir_baris = 3203;
(void)(((((u_last_type)))) = ((((2LL)))));
alir_baris = 3204;
(void)(((((u_advance())))));
alir_baris = 3205;
return ((((0LL))));
}
alir_baris = 3207;
if ((alir_baris = 3207, ((((u_k) == (38LL))) || (((u_k) == (39LL)))))) {
alir_baris = 3208;
if ((alir_baris = 3208, ((((u_k) == (38LL)))))) {
alir_baris = 3209;
(void)(((((u_outs(((((((int64_t)(intptr_t)"1")))))))))));
} else {
alir_baris = 3211;
(void)(((((u_outs(((((((int64_t)(intptr_t)"0")))))))))));
}
alir_baris = 3213;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3214;
(void)(((((u_advance())))));
alir_baris = 3215;
return ((((0LL))));
}
alir_baris = 3217;
if ((alir_baris = 3217, ((((u_k) == (3LL)))))) {
alir_baris = 3218;
(void)(((((u_idx)))) = ((((u_tpos)))));
alir_baris = 3219;
(void)(((((u_last_expr_name)))) = ((((u_idx)))));
alir_baris = 3220;
(void)(((((u_advance())))));
alir_baris = 3221;
if ((alir_baris = 3221, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (18LL)))))) {
alir_baris = 3222;
(void)(((((u_advance())))));
alir_baris = 3223;
(void)(((((u_emit_call(((((u_idx))))))))));
alir_baris = 3224;
(void)(((((u_rng_clear())))));
alir_baris = 3225;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3226;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3227;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3228;
return ((((0LL))));
}
alir_baris = 3230;
(void)(((((u_ty)))) = ((((u_lookup_sym(((((u_idx))))))))));
alir_baris = 3231;
if ((alir_baris = 3231, ((((u_ty) == (0LL)))))) {
alir_baris = 3232;
(void)(((((u_eid)))) = ((((u_variant_enum(((((u_idx))))))))));
alir_baris = 3233;
if ((alir_baris = 3233, ((((u_eid < 0LL)))))) {
alir_baris = 3234;
(void)(((((u_fail(((((((int64_t)(intptr_t)"unknown variable\n")))))))))));
}
alir_baris = 3236;
(void)(((((u_vslot)))) = ((((u_enum_variant_slot(((((u_eid)))), ((((u_idx))))))))));
alir_baris = 3237;
(void)(((((u_outn(((((alir_addsub(u_vslot, (int64_t)1, alir_muldivmod(u_eid, (int64_t)0, 32LL))))))))))));
alir_baris = 3238;
(void)(((((u_last_type)))) = ((((alir_addsub(200LL, (int64_t)0, u_eid))))));
alir_baris = 3239;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3240;
return ((((0LL))));
}
alir_baris = 3242;
if ((alir_baris = 3242, ((((u_ty) == (1LL)))))) {
alir_baris = 3243;
(void)(((((u_last_plain_name)))) = ((((u_idx)))));
}
alir_baris = 3245;
(void)(((((u_last_type)))) = ((((u_ty)))));
alir_baris = 3246;
(void)(((((u_last_lvalue)))) = ((((1LL)))));
alir_baris = 3247;
(void)(((((u_outtok(((((u_idx))))))))));
alir_baris = 3248;
return ((((0LL))));
}
alir_baris = 3250;
if ((alir_baris = 3250, ((((u_k) == (18LL)))))) {
alir_baris = 3251;
(void)(((((u_advance())))));
alir_baris = 3252;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3253;
(void)(((((u_emit_expr())))));
alir_baris = 3254;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 3255;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3256;
return ((((0LL))));
}
alir_baris = 3258;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected expression\n")))))))))));
alir_baris = 3259;
return ((((0LL))));
    return 0;
}

int64_t u_emit_postfix(void) {
alir_baris = 3262;
int64_t u_name_idx = 0;
alir_baris = 3263;
int64_t u_base_ty = 0;
alir_baris = 3264;
int64_t u_base_lv = 0;
alir_baris = 3265;
int64_t u_field_idx = 0;
alir_baris = 3266;
int64_t u_fslot = 0;
alir_baris = 3267;
(void)(((((u_emit_primary())))));
alir_baris = 3268;
(void)(((((u_name_idx)))) = ((((u_last_expr_name)))));
alir_baris = 3269;
(void)(((((u_base_ty)))) = ((((u_last_type)))));
alir_baris = 3270;
(void)(((((u_base_lv)))) = ((((u_last_lvalue)))));
alir_baris = 3271;
while ((alir_baris = 3271, ((((1LL)))))) {
alir_baris = 3272;
if ((alir_baris = 3272, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL)))))) {
alir_baris = 3273;
if ((alir_baris = 3273, ((((u_name_idx < 0LL)))))) {
alir_baris = 3274;
(void)(((((u_fail(((((((int64_t)(intptr_t)"only a variable can be indexed\n")))))))))));
}
alir_baris = 3276;
if ((alir_baris = 3276, ((({ int64_t alir_e178_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_base_ty))))))); int64_t alir_e178_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e178_r = (alir_e178_0  == alir_e178_1); alir_e178_r; }))))) {
alir_baris = 3277;
(void)(((((u_fail(((((((int64_t)(intptr_t)"only an array can be indexed\n")))))))))));
}
alir_baris = 3279;
(void)(((((u_advance())))));
alir_baris = 3280;
(void)(((((({ int64_t alir_q179_0 = ((((u_name_idx)))); int64_t alir_q179_1 = ((((u_array_size_of(((((u_name_idx))))))))); u_check_static_index(alir_q179_0, alir_q179_1); }))))));
alir_baris = 3281;
if ((alir_baris = 3281, ((((u_cc_index_hit) == (1LL)))))) {
alir_baris = 3282;
(void)(((((u_cap_push())))));
alir_baris = 3283;
(void)(((((u_emit_expr())))));
alir_baris = 3284;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3285;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3286;
(void)(((((u_cap_pop())))));
alir_baris = 3287;
(void)(((((u_outc(((((91LL))))))))));
alir_baris = 3288;
(void)(((((u_outnum(((((u_cc_index_val))))))))));
alir_baris = 3289;
(void)(((((u_outc(((((93LL))))))))));
} else if ((alir_baris = 3290, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3291;
(void)(((((u_outc(((((91LL))))))))));
alir_baris = 3292;
(void)(((((u_emit_expr())))));
alir_baris = 3293;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3294;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3295;
(void)(((((u_outc(((((93LL))))))))));
} else if ((alir_baris = 3296, ((({ int64_t alir_e181_0 = (int64_t)(intptr_t)((({ int64_t alir_q180_0 = ((((u_tpos)))); int64_t alir_q180_1 = ((((u_array_size_of(((((u_name_idx))))))))); u_iv_safe(alir_q180_0, alir_q180_1); }))); int64_t alir_e181_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e181_r = (alir_e181_0  == alir_e181_1); alir_e181_r; }))))) {
alir_baris = 3297;
(void)(((((u_outc(((((91LL))))))))));
alir_baris = 3298;
(void)(((((u_emit_expr())))));
alir_baris = 3299;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3300;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3301;
(void)(((((u_outc(((((93LL))))))))));
} else {
alir_baris = 3303;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[alir_idx((int64_t)(")))))))))));
alir_baris = 3304;
(void)(((((u_emit_expr())))));
alir_baris = 3305;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"array index must be int\n")))))))))));
alir_baris = 3306;
(void)(((((u_expect(((((23LL))))))))));
alir_baris = 3307;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (int64_t)(sizeof(")))))))))));
alir_baris = 3308;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 3309;
(void)(((((u_outs(((((((int64_t)(intptr_t)")/sizeof(")))))))))));
alir_baris = 3310;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 3311;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[0])))]")))))))))));
}


alir_baris = 3313;
(void)(((((u_base_ty)))) = ((((u_array_element_type(((((u_base_ty))))))))));
alir_baris = 3314;
(void)(((((u_last_type)))) = ((((u_base_ty)))));
alir_baris = 3315;
(void)(((((u_last_expr_name)))) = ((((u_name_idx)))));
alir_baris = 3316;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3317;
(void)(((((u_last_lvalue)))) = ((((1LL)))));
} else if ((alir_baris = 3318, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (41LL)))))) {
alir_baris = 3319;
(void)(((((u_advance())))));
alir_baris = 3320;
(void)(((((u_field_idx)))) = ((((u_tpos)))));
alir_baris = 3321;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 3322;
if ((alir_baris = 3322, ((((u_base_ty < 100LL))) || (((u_base_ty >= 200LL)))))) {
alir_baris = 3323;
(void)(((((u_fail(((((((int64_t)(intptr_t)"field access needs a struct value\n")))))))))));
}
alir_baris = 3325;
(void)(((((u_fslot)))) = ((((u_struct_field_slot(((((alir_addsub(u_base_ty, (int64_t)1, 100LL))))), ((((u_field_idx))))))))));
alir_baris = 3326;
if ((alir_baris = 3326, ((((u_fslot < 0LL)))))) {
alir_baris = 3327;
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct has no such field\n")))))))))));
}
alir_baris = 3329;
(void)(((((u_outc(((((46LL))))))))));
alir_baris = 3330;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_f_")))))))))));
alir_baris = 3331;
(void)(((((u_outraw(((((u_field_idx))))))))));
alir_baris = 3332;
(void)(((((u_base_ty)))) = ((((u_st_field_ty[alir_idx((int64_t)(((((u_fslot))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))])))));
alir_baris = 3333;
(void)(((((u_last_type)))) = ((((u_base_ty)))));
alir_baris = 3334;
(void)(((((u_last_expr_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3335;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3336;
if ((alir_baris = 3336, ((((u_base_lv) == (0LL)))))) {
alir_baris = 3337;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
} else {
alir_baris = 3339;
(void)(((((u_last_lvalue)))) = ((((2LL)))));
}
alir_baris = 3341;
(void)(((((u_base_lv)))) = ((((u_last_lvalue)))));
alir_baris = 3342;
(void)(((((u_name_idx)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
} else {
alir_baris = 3344;
return ((((0LL))));
}

}
alir_baris = 3347;
return ((((0LL))));
    return 0;
}

int64_t u_emit_unary(void) {
alir_baris = 3350;
int64_t u_k = 0;
alir_baris = 3351;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 3352;
if ((alir_baris = 3352, ((((u_k) == (5LL))) || (((u_k) == (17LL)))))) {
alir_baris = 3353;
(void)(((((u_advance())))));
alir_baris = 3354;
if ((alir_baris = 3354, ((((u_k) == (5LL)))))) {
alir_baris = 3355;
if ((alir_baris = 3355, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)) && ((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 3356;
(void)(((((u_advance())))));
alir_baris = 3357;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(-9223372036854775807LL - 1LL)")))))))))));
} else if ((alir_baris = 3358, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3359;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3360;
(void)(((((u_outc(((((45LL))))))))));
alir_baris = 3361;
(void)(((((u_emit_unary())))));
alir_baris = 3362;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"unary operator expects int\n")))))))))));
alir_baris = 3363;
(void)(((((u_outc(((((41LL))))))))));
} else {
alir_baris = 3365;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_neg(")))))))))));
alir_baris = 3366;
(void)(((((u_emit_unary())))));
alir_baris = 3367;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"unary operator expects int\n")))))))))));
alir_baris = 3368;
(void)(((((u_outc(((((41LL))))))))));
}

alir_baris = 3370;
(void)(((((u_last_type)))) = ((((1LL)))));
} else {
alir_baris = 3372;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3373;
(void)(((((u_outc(((((33LL))))))))));
alir_baris = 3374;
(void)(((((u_emit_unary())))));
alir_baris = 3375;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical not expects bool\n")))))))))));
alir_baris = 3376;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3377;
(void)(((((u_last_type)))) = ((((4LL)))));
}
alir_baris = 3379;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3380;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3381;
return ((((0LL))));
}
alir_baris = 3383;
(void)(((((u_emit_postfix())))));
alir_baris = 3384;
return ((((0LL))));
    return 0;
}

int64_t u_emit_mul(void) {
alir_baris = 3387;
int64_t u_count = 0;
alir_baris = 3388;
int64_t u_op = 0;
alir_baris = 3389;
int64_t u_k = 0;
alir_baris = 3390;
int64_t u_level = 0;
alir_baris = 3391;
int64_t u_op_start = 0;
alir_baris = 3392;
int64_t u_any_call = 0;
alir_baris = 3393;
(void)(((((u_level)))) = ((((u_cap_depth)))));
alir_baris = 3394;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 3395;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3396;
(void)(((((u_cap_push())))));
alir_baris = 3397;
(void)(((((u_emit_unary())))));
alir_baris = 3398;
(void)(((((u_cap_pop())))));
alir_baris = 3399;
(void)(({ int64_t *alir_p182 = &(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))]))))); int64_t alir_v182 = (((((u_cap_last_base))))); *alir_p182 = alir_v182; (void)0; }));
alir_baris = 3400;
(void)(({ int64_t *alir_p183 = &(((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))); int64_t alir_v183 = (((((u_cap_last_len))))); *alir_p183 = alir_v183; (void)0; }));
alir_baris = 3401;
(void)(({ int64_t *alir_p184 = &(((((u_op_call[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]))))); int64_t alir_v184 = (((((u_span_has_call(((((u_op_start)))), ((((u_tpos)))))))))); *alir_p184 = alir_v184; (void)0; }));
alir_baris = 3402;
while ((alir_baris = 3402, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (6LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (7LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (8LL)))))) {
alir_baris = 3403;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3404;
(void)(((((u_op)))) = ((((0LL)))));
alir_baris = 3405;
if ((alir_baris = 3405, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (7LL)))))) {
alir_baris = 3406;
(void)(((((u_op)))) = ((((1LL)))));
} else if ((alir_baris = 3407, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (8LL)))))) {
alir_baris = 3408;
(void)(((((u_op)))) = ((((2LL)))));
}

alir_baris = 3410;
(void)(({ int64_t *alir_p185 = &(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))); int64_t alir_v185 = (((((u_op))))); *alir_p185 = alir_v185; (void)0; }));
alir_baris = 3411;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 3412;
if ((alir_baris = 3412, ((((u_count >= 127LL)))))) {
alir_baris = 3413;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too complex\n")))))))))));
}
alir_baris = 3415;
(void)(((((u_advance())))));
alir_baris = 3416;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3417;
(void)(((((u_cap_push())))));
alir_baris = 3418;
(void)(((((u_emit_unary())))));
alir_baris = 3419;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3420;
(void)(((((u_cap_pop())))));
alir_baris = 3421;
(void)(({ int64_t *alir_p186 = &(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))]))))); int64_t alir_v186 = (((((u_cap_last_base))))); *alir_p186 = alir_v186; (void)0; }));
alir_baris = 3422;
(void)(({ int64_t *alir_p187 = &(((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))); int64_t alir_v187 = (((((u_cap_last_len))))); *alir_p187 = alir_v187; (void)0; }));
alir_baris = 3423;
(void)(({ int64_t *alir_p188 = &(((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]))))); int64_t alir_v188 = (((((u_span_has_call(((((u_op_start)))), ((((u_tpos)))))))))); *alir_p188 = alir_v188; (void)0; }));
}
alir_baris = 3425;
if ((alir_baris = 3425, ((((u_count) == (0LL)))))) {
alir_baris = 3426;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3427;
return ((((0LL))));
}
alir_baris = 3429;
(void)(((((u_any_call)))) = ((((0LL)))));
alir_baris = 3430;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3431;
while ((alir_baris = 3431, ((((u_k <= u_count)))))) {
alir_baris = 3432;
if ((alir_baris = 3432, ((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]) == (1LL)))))) {
alir_baris = 3433;
(void)(((((u_any_call)))) = ((((1LL)))));
}
alir_baris = 3435;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3437;
if ((alir_baris = 3437, ((((u_any_call) == (1LL)))))) {
alir_baris = 3438;
(void)(((((u_emit_arith_seq(((((u_level)))), ((((u_count)))), ((((1LL))))))))));
alir_baris = 3439;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3440;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3441;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3442;
return ((((0LL))));
}
alir_baris = 3444;
if ((alir_baris = 3444, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3445;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3446;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3447;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3448;
while ((alir_baris = 3448, ((((u_k < u_count)))))) {
alir_baris = 3449;
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
alir_baris = 3450;
if ((alir_baris = 3450, ((((u_op) == (0LL)))))) {
alir_baris = 3451;
(void)(((((u_outc(((((42LL))))))))));
} else if ((alir_baris = 3452, ((((u_op) == (1LL)))))) {
alir_baris = 3453;
(void)(((((u_outc(((((47LL))))))))));
} else {
alir_baris = 3455;
(void)(((((u_outc(((((37LL))))))))));
}

alir_baris = 3457;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3458;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3460;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3461;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3462;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3463;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3464;
return ((((0LL))));
}
alir_baris = 3466;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3467;
while ((alir_baris = 3467, ((((u_k < u_count)))))) {
alir_baris = 3468;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_muldivmod(")))))))))));
alir_baris = 3469;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3471;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3472;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3473;
while ((alir_baris = 3473, ((((u_k < u_count)))))) {
alir_baris = 3474;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
alir_baris = 3475;
(void)(((((u_outnum(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))))))));
alir_baris = 3476;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3477;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3478;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 3479;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3481;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3482;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3483;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3484;
return ((((0LL))));
    return 0;
}

int64_t u_emit_add(void) {
alir_baris = 3488;
int64_t u_count = 0;
alir_baris = 3489;
int64_t u_op = 0;
alir_baris = 3490;
int64_t u_k = 0;
alir_baris = 3491;
int64_t u_level = 0;
alir_baris = 3492;
int64_t u_op_start = 0;
alir_baris = 3493;
int64_t u_any_call = 0;
alir_baris = 3494;
(void)(((((u_level)))) = ((((u_cap_depth)))));
alir_baris = 3495;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 3496;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3497;
(void)(((((u_cap_push())))));
alir_baris = 3498;
(void)(((((u_emit_mul())))));
alir_baris = 3499;
(void)(((((u_cap_pop())))));
alir_baris = 3500;
(void)(({ int64_t *alir_p189 = &(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))]))))); int64_t alir_v189 = (((((u_cap_last_base))))); *alir_p189 = alir_v189; (void)0; }));
alir_baris = 3501;
(void)(({ int64_t *alir_p190 = &(((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))); int64_t alir_v190 = (((((u_cap_last_len))))); *alir_p190 = alir_v190; (void)0; }));
alir_baris = 3502;
(void)(({ int64_t *alir_p191 = &(((((u_op_call[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]))))); int64_t alir_v191 = (((((u_span_has_call(((((u_op_start)))), ((((u_tpos)))))))))); *alir_p191 = alir_v191; (void)0; }));
alir_baris = 3503;
while ((alir_baris = 3503, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (4LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 3504;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3505;
(void)(((((u_op)))) = ((((0LL)))));
alir_baris = 3506;
if ((alir_baris = 3506, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (5LL)))))) {
alir_baris = 3507;
(void)(((((u_op)))) = ((((1LL)))));
}
alir_baris = 3509;
(void)(({ int64_t *alir_p192 = &(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))); int64_t alir_v192 = (((((u_op))))); *alir_p192 = alir_v192; (void)0; }));
alir_baris = 3510;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 3511;
if ((alir_baris = 3511, ((((u_count >= 127LL)))))) {
alir_baris = 3512;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too complex\n")))))))))));
}
alir_baris = 3514;
(void)(((((u_advance())))));
alir_baris = 3515;
(void)(((((u_op_start)))) = ((((u_tpos)))));
alir_baris = 3516;
(void)(((((u_cap_push())))));
alir_baris = 3517;
(void)(((((u_emit_mul())))));
alir_baris = 3518;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"arithmetic expects int\n")))))))))));
alir_baris = 3519;
(void)(((((u_cap_pop())))));
alir_baris = 3520;
(void)(({ int64_t *alir_p193 = &(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))]))))); int64_t alir_v193 = (((((u_cap_last_base))))); *alir_p193 = alir_v193; (void)0; }));
alir_baris = 3521;
(void)(({ int64_t *alir_p194 = &(((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))); int64_t alir_v194 = (((((u_cap_last_len))))); *alir_p194 = alir_v194; (void)0; }));
alir_baris = 3522;
(void)(({ int64_t *alir_p195 = &(((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_count)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]))))); int64_t alir_v195 = (((((u_span_has_call(((((u_op_start)))), ((((u_tpos)))))))))); *alir_p195 = alir_v195; (void)0; }));
}
alir_baris = 3524;
if ((alir_baris = 3524, ((((u_count) == (0LL)))))) {
alir_baris = 3525;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3526;
return ((((0LL))));
}
alir_baris = 3528;
(void)(((((u_any_call)))) = ((((0LL)))));
alir_baris = 3529;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3530;
while ((alir_baris = 3530, ((((u_k <= u_count)))))) {
alir_baris = 3531;
if ((alir_baris = 3531, ((((u_op_call[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_call)/sizeof(u_op_call[0])))]) == (1LL)))))) {
alir_baris = 3532;
(void)(((((u_any_call)))) = ((((1LL)))));
}
alir_baris = 3534;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3536;
if ((alir_baris = 3536, ((((u_any_call) == (1LL)))))) {
alir_baris = 3537;
(void)(((((u_emit_arith_seq(((((u_level)))), ((((u_count)))), ((((0LL))))))))));
alir_baris = 3538;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3539;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3540;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3541;
return ((((0LL))));
}
alir_baris = 3543;
if ((alir_baris = 3543, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 3544;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3545;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3546;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3547;
while ((alir_baris = 3547, ((((u_k < u_count)))))) {
alir_baris = 3548;
(void)(((((u_op)))) = ((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))])))));
alir_baris = 3549;
if ((alir_baris = 3549, ((((u_op) == (0LL)))))) {
alir_baris = 3550;
(void)(((((u_outc(((((43LL))))))))));
} else {
alir_baris = 3552;
(void)(((((u_outc(((((45LL))))))))));
}
alir_baris = 3554;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3555;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3557;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3558;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3559;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3560;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3561;
return ((((0LL))));
}
alir_baris = 3563;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3564;
while ((alir_baris = 3564, ((((u_k < u_count)))))) {
alir_baris = 3565;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_addsub(")))))))))));
alir_baris = 3566;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3568;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_muldivmod(u_level, (int64_t)0, 128LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3569;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 3570;
while ((alir_baris = 3570, ((((u_k < u_count)))))) {
alir_baris = 3571;
(void)(((((u_outs(((((((int64_t)(intptr_t)", (int64_t)")))))))))));
alir_baris = 3572;
(void)(((((u_outnum(((((u_op_code[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_op_code)/sizeof(u_op_code[0])))]))))))))));
alir_baris = 3573;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
alir_baris = 3574;
(void)(((((u_cap_emit(((((u_op_base[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_base)/sizeof(u_op_base[0])))])))), ((((u_op_len[alir_idx((int64_t)(((((alir_addsub(alir_addsub(alir_muldivmod(u_level, (int64_t)0, 128LL), (int64_t)0, u_k), (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_op_len)/sizeof(u_op_len[0])))]))))))))));
alir_baris = 3575;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 3576;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 3578;
(void)(((((u_last_type)))) = ((((1LL)))));
alir_baris = 3579;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3580;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3581;
return ((((0LL))));
    return 0;
}

int64_t u_emit_rel(void) {
alir_baris = 3585;
int64_t u_had = 0;
alir_baris = 3586;
int64_t u_op = 0;
alir_baris = 3587;
int64_t u_start = 0;
alir_baris = 3588;
int64_t u_lend = 0;
alir_baris = 3589;
int64_t u_rstart = 0;
alir_baris = 3590;
int64_t u_rend = 0;
alir_baris = 3591;
int64_t u_lbase = 0;
alir_baris = 3592;
int64_t u_llen = 0;
alir_baris = 3593;
int64_t u_rbase = 0;
alir_baris = 3594;
int64_t u_rlen = 0;
alir_baris = 3595;
int64_t u_lcall = 0;
alir_baris = 3596;
int64_t u_rcall = 0;
alir_baris = 3597;
int64_t u_id = 0;
alir_baris = 3598;
int64_t u_entry_top = 0;
alir_baris = 3599;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3600;
if ((alir_baris = 3600, ((({ int64_t alir_e196_0 = (int64_t)(intptr_t)((u_expr_has_call_here())); int64_t alir_e196_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e196_r = (alir_e196_0  == alir_e196_1); alir_e196_r; }))))) {
alir_baris = 3601;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3602;
(void)(((((u_emit_add())))));
alir_baris = 3603;
if ((alir_baris = 3603, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3604;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3605;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3606;
if ((alir_baris = 3606, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL)))))) {
alir_baris = 3607;
(void)(((((u_advance())))));
alir_baris = 3608;
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if ((alir_baris = 3609, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL)))))) {
alir_baris = 3610;
(void)(((((u_advance())))));
alir_baris = 3611;
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if ((alir_baris = 3612, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL)))))) {
alir_baris = 3613;
(void)(((((u_advance())))));
alir_baris = 3614;
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
alir_baris = 3616;
(void)(((((u_advance())))));
alir_baris = 3617;
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


alir_baris = 3619;
(void)(((((u_emit_add())))));
alir_baris = 3620;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3621;
if ((alir_baris = 3621, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3622;
(void)(((((u_fail(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
}
}
alir_baris = 3625;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3626;
if ((alir_baris = 3626, ((((u_had) == (1LL)))))) {
alir_baris = 3627;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3628;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3629;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3631;
return ((((0LL))));
}
alir_baris = 3633;
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
alir_baris = 3634;
(void)(((((u_start)))) = ((((u_tpos)))));
alir_baris = 3635;
(void)(((((u_cap_push())))));
alir_baris = 3636;
(void)(((((u_emit_add())))));
alir_baris = 3637;
(void)(((((u_cap_pop())))));
alir_baris = 3638;
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
alir_baris = 3639;
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
alir_baris = 3640;
(void)(((((u_lend)))) = ((((u_tpos)))));
alir_baris = 3641;
(void)(((((u_lcall)))) = ((((u_span_has_call(((((u_start)))), ((((u_lend))))))))));
alir_baris = 3642;
if ((alir_baris = 3642, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3643;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3644;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3645;
(void)(((((u_op)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 3646;
(void)(((((u_advance())))));
alir_baris = 3647;
(void)(((((u_rstart)))) = ((((u_tpos)))));
alir_baris = 3648;
(void)(((((u_cap_push())))));
alir_baris = 3649;
(void)(((((u_emit_add())))));
alir_baris = 3650;
(void)(((((u_cap_pop())))));
alir_baris = 3651;
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
alir_baris = 3652;
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
alir_baris = 3653;
(void)(((((u_rend)))) = ((((u_tpos)))));
alir_baris = 3654;
(void)(((((u_rcall)))) = ((((u_span_has_call(((((u_rstart)))), ((((u_rend))))))))));
alir_baris = 3655;
(void)(((((u_need_int(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
alir_baris = 3656;
if ((alir_baris = 3656, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (9LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (10LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (11LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (12LL)))))) {
alir_baris = 3657;
(void)(((((u_fail(((((((int64_t)(intptr_t)"comparison expects int\n")))))))))));
}
alir_baris = 3659;
if ((alir_baris = 3659, ((((u_lcall) == (1LL))) || (((u_rcall) == (1LL)))))) {
alir_baris = 3660;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 3661;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 3662;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_c")))))))))));
alir_baris = 3663;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3664;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (")))))))))));
alir_baris = 3665;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3666;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); int64_t alir_c")))))))))));
alir_baris = 3667;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3668;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1 = (")))))))))));
alir_baris = 3669;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3670;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); (alir_c")))))))))));
alir_baris = 3671;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3672;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 ")))))))))));
alir_baris = 3673;
if ((alir_baris = 3673, ((((u_op) == (9LL)))))) {
alir_baris = 3674;
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if ((alir_baris = 3675, ((((u_op) == (10LL)))))) {
alir_baris = 3676;
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if ((alir_baris = 3677, ((((u_op) == (11LL)))))) {
alir_baris = 3678;
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
alir_baris = 3680;
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


alir_baris = 3682;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_c")))))))))));
alir_baris = 3683;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3684;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1); })")))))))))));
} else {
alir_baris = 3686;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3687;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3688;
if ((alir_baris = 3688, ((((u_op) == (9LL)))))) {
alir_baris = 3689;
(void)(((((u_outs(((((((int64_t)(intptr_t)" < ")))))))))));
} else if ((alir_baris = 3690, ((((u_op) == (10LL)))))) {
alir_baris = 3691;
(void)(((((u_outs(((((((int64_t)(intptr_t)" > ")))))))))));
} else if ((alir_baris = 3692, ((((u_op) == (11LL)))))) {
alir_baris = 3693;
(void)(((((u_outs(((((((int64_t)(intptr_t)" <= ")))))))))));
} else {
alir_baris = 3695;
(void)(((((u_outs(((((((int64_t)(intptr_t)" >= ")))))))))));
}


alir_baris = 3697;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3698;
(void)(((((u_outc(((((41LL))))))))));
}
} else {
alir_baris = 3701;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3702;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3703;
(void)(((((u_outc(((((41LL))))))))));
}
alir_baris = 3705;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3706;
if ((alir_baris = 3706, ((((u_had) == (1LL)))))) {
alir_baris = 3707;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3708;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3709;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3711;
return ((((0LL))));
    return 0;
}

int64_t u_emit_eq(void) {
alir_baris = 3715;
int64_t u_had = 0;
alir_baris = 3716;
int64_t u_cur = 0;
alir_baris = 3717;
int64_t u_neg = 0;
alir_baris = 3718;
int64_t u_id = 0;
alir_baris = 3719;
int64_t u_ty = 0;
alir_baris = 3720;
int64_t u_count = 0;
alir_baris = 3721;
int64_t u_entry_top = 0;
alir_baris = 3722;
int64_t u_lbase = 0;
alir_baris = 3723;
int64_t u_llen = 0;
alir_baris = 3724;
int64_t u_rbase = 0;
alir_baris = 3725;
int64_t u_rlen = 0;
alir_baris = 3726;
if ((alir_baris = 3726, ((({ int64_t alir_e197_0 = (int64_t)(intptr_t)((u_expr_has_call_here())); int64_t alir_e197_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e197_r = (alir_e197_0  == alir_e197_1); alir_e197_r; }))))) {
alir_baris = 3727;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3728;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 3729;
(void)(((((u_cap_push())))));
alir_baris = 3730;
(void)(((((u_emit_rel())))));
alir_baris = 3731;
(void)(((((u_cap_pop())))));
alir_baris = 3732;
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
alir_baris = 3733;
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
alir_baris = 3734;
(void)(((((u_cur)))) = ((((u_last_type)))));
alir_baris = 3735;
if ((alir_baris = 3735, ((((u_cur) == (2LL)) && (((((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))))))))) {
alir_baris = 3736;
if ((alir_baris = 3736, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL)))))) {
alir_baris = 3737;
(void)(((((u_advance())))));
alir_baris = 3738;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)(")))))))))));
} else {
alir_baris = 3740;
(void)(((((u_advance())))));
alir_baris = 3741;
(void)(((((u_neg)))) = ((((1LL)))));
alir_baris = 3742;
(void)(((((u_outs(((((((int64_t)(intptr_t)"!(alir_teks_eq((const char *)(intptr_t)(")))))))))));
}
alir_baris = 3744;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3745;
(void)(((((u_outs(((((((int64_t)(intptr_t)"), (const char *)(intptr_t)(")))))))))));
alir_baris = 3746;
(void)(((((u_emit_rel())))));
alir_baris = 3747;
if ((alir_baris = 3747, ((((u_last_type) != (2LL)))))) {
alir_baris = 3748;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3750;
if ((alir_baris = 3750, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3751;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3753;
if ((alir_baris = 3753, ((((u_neg) == (1LL)))))) {
alir_baris = 3754;
(void)(((((u_outs(((((((int64_t)(intptr_t)")))")))))))))));
} else {
alir_baris = 3756;
(void)(((((u_outs(((((((int64_t)(intptr_t)"))")))))))))));
}
alir_baris = 3758;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3759;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3760;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3761;
return ((((0LL))));
}
alir_baris = 3763;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3764;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3765;
while ((alir_baris = 3765, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3766;
if ((alir_baris = 3766, ((((u_had) == (0LL)))))) {
alir_baris = 3767;
if ((alir_baris = 3767, ((((u_cur) != (1LL)) && ((u_cur) != (4LL)) && ((u_cur) != (5LL)) && ((u_cur) != (6LL)) && ((u_cur < 200LL)))))) {
alir_baris = 3768;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality expects int, bool, ptr, or enum\n")))))))))));
}
}
alir_baris = 3771;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3772;
if ((alir_baris = 3772, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL)))))) {
alir_baris = 3773;
(void)(((((u_advance())))));
alir_baris = 3774;
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
} else {
alir_baris = 3776;
(void)(((((u_advance())))));
alir_baris = 3777;
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
}
alir_baris = 3779;
(void)(((((u_emit_rel())))));
alir_baris = 3780;
if ((alir_baris = 3780, ((((u_last_type) != (u_cur)))))) {
alir_baris = 3781;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3783;
(void)(((((u_cur)))) = ((((4LL)))));
}
alir_baris = 3785;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3786;
if ((alir_baris = 3786, ((((u_had) == (1LL)))))) {
alir_baris = 3787;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3788;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3789;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3791;
return ((((0LL))));
}
alir_baris = 3793;
(void)(((((u_entry_top)))) = ((((u_cap_top)))));
alir_baris = 3794;
(void)(((((u_cap_push())))));
alir_baris = 3795;
(void)(((((u_emit_rel())))));
alir_baris = 3796;
(void)(((((u_cap_pop())))));
alir_baris = 3797;
(void)(((((u_lbase)))) = ((((u_cap_last_base)))));
alir_baris = 3798;
(void)(((((u_llen)))) = ((((u_cap_last_len)))));
alir_baris = 3799;
(void)(((((u_cur)))) = ((((u_last_type)))));
alir_baris = 3800;
if ((alir_baris = 3800, ((((u_cur) == (2LL)) && (((((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL))))))))))) {
alir_baris = 3801;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 3802;
if ((alir_baris = 3802, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3803;
(void)(((((u_neg)))) = ((((1LL)))));
}
alir_baris = 3805;
(void)(((((u_advance())))));
alir_baris = 3806;
(void)(((((u_cap_push())))));
alir_baris = 3807;
(void)(((((u_emit_rel())))));
alir_baris = 3808;
(void)(((((u_cap_pop())))));
alir_baris = 3809;
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
alir_baris = 3810;
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
alir_baris = 3811;
if ((alir_baris = 3811, ((((u_last_type) != (2LL)))))) {
alir_baris = 3812;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3814;
if ((alir_baris = 3814, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3815;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3817;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 3818;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 3819;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_e")))))))))));
alir_baris = 3820;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3821;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3822;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3823;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); int64_t alir_e")))))))))));
alir_baris = 3824;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3825;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1 = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3826;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3827;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 3828;
if ((alir_baris = 3828, ((((u_neg) == (1LL)))))) {
alir_baris = 3829;
(void)(((((u_outs(((((((int64_t)(intptr_t)"!(")))))))))));
}
alir_baris = 3831;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_teks_eq((const char *)(intptr_t)alir_e")))))))))));
alir_baris = 3832;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3833;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0, (const char *)(intptr_t)alir_e")))))))))));
alir_baris = 3834;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3835;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1)")))))))))));
alir_baris = 3836;
if ((alir_baris = 3836, ((((u_neg) == (1LL)))))) {
alir_baris = 3837;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
}
alir_baris = 3839;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; })")))))))))));
alir_baris = 3840;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3841;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3842;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3843;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3844;
return ((((0LL))));
}
alir_baris = 3846;
if ((alir_baris = 3846, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (13LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (14LL)))))) {
alir_baris = 3847;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3848;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3849;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3850;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3851;
return ((((0LL))));
}
alir_baris = 3853;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3854;
(void)(((((u_id)))) = ((((u_seq_id)))));
alir_baris = 3855;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 3856;
(void)(((((u_outs(((((((int64_t)(intptr_t)"({ int64_t alir_e")))))))))));
alir_baris = 3857;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3858;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3859;
(void)(((((u_cap_emit(((((u_lbase)))), ((((u_llen))))))))));
alir_baris = 3860;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 3861;
(void)(((((u_count)))) = ((((0LL)))));
alir_baris = 3862;
while ((alir_baris = 3862, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (13LL))) || (((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3863;
if ((alir_baris = 3863, ((((u_had) == (0LL)))))) {
alir_baris = 3864;
if ((alir_baris = 3864, ((((u_cur) != (1LL)) && ((u_cur) != (4LL)) && ((u_cur) != (5LL)) && ((u_cur) != (6LL)) && ((u_cur < 200LL)))))) {
alir_baris = 3865;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality expects int, bool, ptr, or enum\n")))))))))));
}
}
alir_baris = 3868;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3869;
(void)(((((u_neg)))) = ((((0LL)))));
alir_baris = 3870;
if ((alir_baris = 3870, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (14LL)))))) {
alir_baris = 3871;
(void)(((((u_neg)))) = ((((1LL)))));
}
alir_baris = 3873;
(void)(((((u_advance())))));
alir_baris = 3874;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3875;
(void)(((((u_cap_push())))));
alir_baris = 3876;
(void)(((((u_emit_rel())))));
alir_baris = 3877;
(void)(((((u_cap_pop())))));
alir_baris = 3878;
(void)(((((u_rbase)))) = ((((u_cap_last_base)))));
alir_baris = 3879;
(void)(((((u_rlen)))) = ((((u_cap_last_len)))));
alir_baris = 3880;
(void)(((((u_ty)))) = ((((u_last_type)))));
alir_baris = 3881;
if ((alir_baris = 3881, ((((u_ty) != (u_cur)))))) {
alir_baris = 3882;
(void)(((((u_fail(((((((int64_t)(intptr_t)"equality operands must match\n")))))))))));
}
alir_baris = 3884;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_e")))))))))));
alir_baris = 3885;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3886;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 3887;
(void)(((((u_outnum(((((alir_addsub(u_count, (int64_t)0, 1LL)))))))))));
alir_baris = 3888;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (int64_t)(intptr_t)(")))))))))));
alir_baris = 3889;
(void)(((((u_cap_emit(((((u_rbase)))), ((((u_rlen))))))))));
alir_baris = 3890;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 3891;
if ((alir_baris = 3891, ((((u_count) == (0LL)))))) {
alir_baris = 3892;
(void)(((((u_outs(((((((int64_t)(intptr_t)"int64_t alir_e")))))))))));
alir_baris = 3893;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3894;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r = (alir_e")))))))))));
alir_baris = 3895;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3896;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_0 ")))))))))));
alir_baris = 3897;
if ((alir_baris = 3897, ((((u_neg) == (1LL)))))) {
alir_baris = 3898;
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
} else {
alir_baris = 3900;
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
}
alir_baris = 3902;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3903;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3904;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_1); ")))))))))));
} else {
alir_baris = 3906;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3907;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3908;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r = (alir_e")))))))))));
alir_baris = 3909;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3910;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r ")))))))))));
alir_baris = 3911;
if ((alir_baris = 3911, ((((u_neg) == (1LL)))))) {
alir_baris = 3912;
(void)(((((u_outs(((((((int64_t)(intptr_t)" != ")))))))))));
} else {
alir_baris = 3914;
(void)(((((u_outs(((((((int64_t)(intptr_t)" == ")))))))))));
}
alir_baris = 3916;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3917;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3918;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 3919;
(void)(((((u_outnum(((((alir_addsub(u_count, (int64_t)0, 1LL)))))))))));
alir_baris = 3920;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
}
alir_baris = 3922;
(void)(((((u_count)))) = ((((alir_addsub(u_count, (int64_t)0, 1LL))))));
alir_baris = 3923;
(void)(((((u_cur)))) = ((((4LL)))));
}
alir_baris = 3925;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_e")))))))))));
alir_baris = 3926;
(void)(((((u_outnum(((((u_id))))))))));
alir_baris = 3927;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_r; })")))))))))));
alir_baris = 3928;
(void)(((((u_cap_top)))) = ((((u_entry_top)))));
alir_baris = 3929;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3930;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3931;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 3932;
return ((((0LL))));
    return 0;
}

int64_t u_emit_and(void) {
alir_baris = 3936;
int64_t u_had = 0;
alir_baris = 3937;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3938;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3939;
(void)(((((u_emit_eq())))));
alir_baris = 3940;
while ((alir_baris = 3940, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (15LL)))))) {
alir_baris = 3941;
if ((alir_baris = 3941, ((((u_had) == (0LL)))))) {
alir_baris = 3942;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3944;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3945;
(void)(((((u_advance())))));
alir_baris = 3946;
(void)(((((u_outs(((((((int64_t)(intptr_t)" && ")))))))))));
alir_baris = 3947;
(void)(((((u_emit_eq())))));
alir_baris = 3948;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3950;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3951;
if ((alir_baris = 3951, ((((u_had) == (1LL)))))) {
alir_baris = 3952;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3953;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3954;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3956;
return ((((0LL))));
    return 0;
}

int64_t u_emit_or(void) {
alir_baris = 3960;
int64_t u_had = 0;
alir_baris = 3961;
(void)(((((u_had)))) = ((((0LL)))));
alir_baris = 3962;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 3963;
(void)(((((u_emit_and())))));
alir_baris = 3964;
while ((alir_baris = 3964, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (16LL)))))) {
alir_baris = 3965;
if ((alir_baris = 3965, ((((u_had) == (0LL)))))) {
alir_baris = 3966;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3968;
(void)(((((u_had)))) = ((((1LL)))));
alir_baris = 3969;
(void)(((((u_advance())))));
alir_baris = 3970;
(void)(((((u_outs(((((((int64_t)(intptr_t)" || ")))))))))));
alir_baris = 3971;
(void)(((((u_emit_and())))));
alir_baris = 3972;
(void)(((((u_need_bool(((((((int64_t)(intptr_t)"logical operator expects bool\n")))))))))));
}
alir_baris = 3974;
(void)(((((u_outc(((((41LL))))))))));
alir_baris = 3975;
if ((alir_baris = 3975, ((((u_had) == (1LL)))))) {
alir_baris = 3976;
(void)(((((u_last_type)))) = ((((4LL)))));
alir_baris = 3977;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 3978;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
}
alir_baris = 3980;
return ((((0LL))));
    return 0;
}

int64_t u_emit_expr(void) {
alir_baris = 3984;
int64_t u_i = 0;
alir_baris = 3985;
int64_t u_idx = 0;
alir_baris = 3986;
int64_t u_matched = 0;
alir_baris = 3987;
if ((alir_baris = 3987, ((((u_replay_active) == (1LL)))))) {
alir_baris = 3988;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 3989;
(void)(((((u_matched)))) = ((((0LL)))));
alir_baris = 3990;
while ((alir_baris = 3990, ((((u_i < u_replay_count)) && ((u_matched) == (0LL)))))) {
alir_baris = 3991;
(void)(((((u_idx)))) = ((((alir_addsub(u_replay_base, (int64_t)0, u_i))))));
alir_baris = 3992;
if ((alir_baris = 3992, ((((u_tpos) == (u_arg_spos[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_spos)/sizeof(u_arg_spos[0])))])))))) {
alir_baris = 3993;
(void)(((((u_matched)))) = ((((1LL)))));
alir_baris = 3994;
if ((alir_baris = 3994, ((({ int64_t alir_e198_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_arg_ty[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))]))))))); int64_t alir_e198_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e198_r = (alir_e198_0  == alir_e198_1); alir_e198_r; }))))) {
alir_baris = 3995;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_q")))))))))));
alir_baris = 3996;
(void)(((((u_outnum(((((u_replay_id))))))))));
alir_baris = 3997;
(void)(((((u_outs(((((((int64_t)(intptr_t)"_")))))))))));
alir_baris = 3998;
(void)(((((u_outnum(((((u_i))))))))));
alir_baris = 3999;
(void)(((((u_last_type)))) = ((((u_arg_ty[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_ty)/sizeof(u_arg_ty[0])))])))));
alir_baris = 4000;
(void)(((((u_last_lvalue)))) = ((((0LL)))));
alir_baris = 4001;
(void)(((((u_last_plain_name)))) = ((((alir_addsub(0LL, (int64_t)1, 1LL))))));
alir_baris = 4002;
(void)(((((u_last_expr_name)))) = ((((u_arg_name[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_name)/sizeof(u_arg_name[0])))])))));
alir_baris = 4003;
(void)(((((u_tpos)))) = ((((u_arg_epos[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_arg_epos)/sizeof(u_arg_epos[0])))])))));
alir_baris = 4004;
return ((((0LL))));
}
} else {
alir_baris = 4007;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
}
alir_baris = 4010;
if ((alir_baris = 4010, ((((u_matched) == (0LL)))))) {
alir_baris = 4011;
(void)(((((u_fail(((((((int64_t)(intptr_t)"internal error: call replay mismatch\n")))))))))));
}
}
alir_baris = 4014;
if ((alir_baris = 4014, ((((u_expr_depth >= 256LL)))))) {
alir_baris = 4015;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expression too deeply nested\n")))))))))));
}
alir_baris = 4017;
(void)(((((u_expr_depth)))) = ((((alir_addsub(u_expr_depth, (int64_t)0, 1LL))))));
alir_baris = 4018;
(void)(((((u_emit_or())))));
alir_baris = 4019;
(void)(((((u_expr_depth)))) = ((((alir_addsub(u_expr_depth, (int64_t)1, 1LL))))));
alir_baris = 4020;
if ((alir_baris = 4020, ((((u_cap_depth) == (0LL)))))) {
alir_baris = 4021;
(void)(((((u_cap_top)))) = ((((0LL)))));
}
alir_baris = 4023;
return ((((0LL))));
    return 0;
}

int64_t u_counter_step(void) {
alir_baris = 4031;
int64_t u_k = 0;
alir_baris = 4032;
int64_t u_s = 0;
alir_baris = 4033;
if ((alir_baris = 4033, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (3LL)))))) {
alir_baris = 4034;
return ((((0LL))));
}
alir_baris = 4036;
if ((alir_baris = 4036, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (4LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (5LL)))))) {
alir_baris = 4037;
return ((((0LL))));
}
alir_baris = 4039;
if ((alir_baris = 4039, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (1LL))) || (((u_tval[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))]) != (1LL))) || (((u_tmin[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 2LL)))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL)))))) {
alir_baris = 4040;
return ((((0LL))));
}
alir_baris = 4042;
if ((alir_baris = 4042, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 3LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)))))) {
alir_baris = 4043;
return ((((0LL))));
}
alir_baris = 4045;
(void)(((((u_s)))) = ((((u_rng_slot(((((u_tpos))))))))));
alir_baris = 4046;
(void)(((((u_k)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
alir_baris = 4047;
while ((alir_baris = 4047, ((((u_k >= 0LL)))))) {
alir_baris = 4048;
if ((alir_baris = 4048, ((((u_lp_on[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_on)/sizeof(u_lp_on[0])))]) == (1LL)) && ((u_lp_slot[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_slot)/sizeof(u_lp_slot[0])))]) == (u_s)))))) {
alir_baris = 4049;
if ((alir_baris = 4049, ((((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (4LL)))))) {
alir_baris = 4050;
if ((alir_baris = 4050, ((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (1LL)))))) {
alir_baris = 4051;
return ((((0LL))));
}
alir_baris = 4053;
if ((alir_baris = 4053, ((((u_lp_le[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_le)/sizeof(u_lp_le[0])))]) == (1LL)) && ((u_lp_limit[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_limit)/sizeof(u_lp_limit[0])))]) == (9223372036854775807LL)))))) {
alir_baris = 4054;
return ((((0LL))));
}
alir_baris = 4056;
return ((((1LL))));
}
alir_baris = 4058;
if ((alir_baris = 4058, ((((u_lp_desc[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_lp_desc)/sizeof(u_lp_desc[0])))]) == (0LL)))))) {
alir_baris = 4059;
return ((((0LL))));
}
alir_baris = 4061;
return ((((1LL))));
}
alir_baris = 4063;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)1, 1LL))))));
}
alir_baris = 4065;
return ((((0LL))));
    return 0;
}

int64_t u_stmt_assign_kind(int64_t u_start) {
    (void)u_start;
alir_baris = 4072;
int64_t u_p = 0;
alir_baris = 4073;
int64_t u_depth = 0;
alir_baris = 4074;
int64_t u_indexed = 0;
alir_baris = 4075;
int64_t u_k = 0;
alir_baris = 4076;
(void)(((((u_p)))) = ((((u_start)))));
alir_baris = 4077;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 4078;
(void)(((((u_indexed)))) = ((((0LL)))));
alir_baris = 4079;
while ((alir_baris = 4079, ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 4080;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 4081;
if ((alir_baris = 4081, ((((u_depth) == (0LL)) && ((u_k) == (25LL)))))) {
alir_baris = 4082;
return ((((0LL))));
}
alir_baris = 4084;
if ((alir_baris = 4084, ((((u_depth) == (0LL)) && ((u_k) == (27LL)))))) {
alir_baris = 4085;
if ((alir_baris = 4085, ((((u_indexed) == (1LL)))))) {
alir_baris = 4086;
return ((((2LL))));
}
alir_baris = 4088;
return ((((1LL))));
}
alir_baris = 4090;
if ((alir_baris = 4090, ((((u_k) == (22LL)))))) {
alir_baris = 4091;
(void)(((((u_indexed)))) = ((((1LL)))));
}
alir_baris = 4093;
if ((alir_baris = 4093, ((((u_k) == (18LL))) || (((u_k) == (20LL))) || (((u_k) == (22LL)))))) {
alir_baris = 4094;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4095, ((((u_k) == (19LL))) || (((u_k) == (21LL))) || (((u_k) == (23LL)))))) {
alir_baris = 4096;
if ((alir_baris = 4096, ((((u_depth > 0LL)))))) {
alir_baris = 4097;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
}

alir_baris = 4100;
(void)(((((u_p)))) = ((((alir_addsub(u_p, (int64_t)0, 1LL))))));
}
alir_baris = 4102;
return ((((0LL))));
    return 0;
}

int64_t u_emit_stmt(void) {
alir_baris = 4106;
int64_t u_k = 0;
alir_baris = 4107;
int64_t u_lhs_type = 0;
alir_baris = 4108;
int64_t u_lhs_tok = 0;
alir_baris = 4109;
int64_t u_rhs_start = 0;
alir_baris = 4110;
int64_t u_plain_lhs = 0;
alir_baris = 4111;
int64_t u_step = 0;
alir_baris = 4112;
int64_t u_saved_fast = 0;
alir_baris = 4113;
int64_t u_ln = 0;
alir_baris = 4114;
int64_t u_assign_kind = 0;
alir_baris = 4115;
int64_t u_lhs_base = 0;
alir_baris = 4116;
int64_t u_lhs_len = 0;
alir_baris = 4117;
int64_t u_lhs_lvalue = 0;
alir_baris = 4118;
int64_t u_seq = 0;
alir_baris = 4119;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 4120;
if ((alir_baris = 4120, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4121;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_baris = ")))))))))));
alir_baris = 4122;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 4123;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4125;
(void)(((((u_k)))) = ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))])))));
alir_baris = 4126;
if ((alir_baris = 4126, ((((u_k) == (30LL)))))) {
alir_baris = 4127;
(void)(((((u_emit_state_decl(((((0LL))))))))));
alir_baris = 4128;
return ((((0LL))));
}
alir_baris = 4130;
if ((alir_baris = 4130, ((((u_k) == (32LL)))))) {
alir_baris = 4131;
(void)(((((u_emit_if())))));
alir_baris = 4132;
return ((((0LL))));
}
alir_baris = 4134;
if ((alir_baris = 4134, ((((u_k) == (34LL)))))) {
alir_baris = 4135;
(void)(((((u_emit_while())))));
alir_baris = 4136;
return ((((0LL))));
}
alir_baris = 4138;
if ((alir_baris = 4138, ((((u_k) == (35LL)))))) {
alir_baris = 4139;
(void)(((((u_advance())))));
alir_baris = 4140;
(void)(((((u_outs(((((((int64_t)(intptr_t)"return ")))))))))));
alir_baris = 4141;
(void)(((((u_emit_expr())))));
alir_baris = 4142;
if ((alir_baris = 4142, ((((u_last_type) != (u_cur_ret)))))) {
alir_baris = 4143;
(void)(((((u_fail(((((((int64_t)(intptr_t)"return type mismatch\n")))))))))));
}
alir_baris = 4145;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4146;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4147;
return ((((0LL))));
}
alir_baris = 4149;
(void)(((((u_assign_kind)))) = ((((u_stmt_assign_kind(((((u_tpos))))))))));
alir_baris = 4150;
if ((alir_baris = 4150, ((((u_assign_kind) == (2LL)))))) {
alir_baris = 4151;
(void)(((((u_cap_push())))));
alir_baris = 4152;
(void)(((((u_emit_expr())))));
alir_baris = 4153;
(void)(((((u_cap_pop())))));
alir_baris = 4154;
(void)(((((u_lhs_base)))) = ((((u_cap_last_base)))));
alir_baris = 4155;
(void)(((((u_lhs_len)))) = ((((u_cap_last_len)))));
alir_baris = 4156;
if ((alir_baris = 4156, ((((u_cap_depth) == (0LL)))))) {
alir_baris = 4157;
(void)(((((u_cap_top)))) = ((((0LL)))));
}
alir_baris = 4159;
(void)(((((u_lhs_type)))) = ((((u_last_type)))));
alir_baris = 4160;
(void)(((((u_lhs_lvalue)))) = ((((u_last_lvalue)))));
alir_baris = 4161;
if ((alir_baris = 4161, ((((u_lhs_lvalue) == (0LL)))))) {
alir_baris = 4162;
(void)(((((u_fail(((((((int64_t)(intptr_t)"invalid assignment target\n")))))))))));
}
alir_baris = 4164;
if ((alir_baris = 4164, ((({ int64_t alir_e199_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_lhs_type))))))); int64_t alir_e199_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e199_r = (alir_e199_0  == alir_e199_1); alir_e199_r; }))))) {
alir_baris = 4165;
(void)(((((u_fail(((((((int64_t)(intptr_t)"cannot assign to an array\n")))))))))));
}
alir_baris = 4167;
(void)(((((u_expect(((((27LL))))))))));
alir_baris = 4168;
(void)(((((u_seq)))) = ((((u_seq_id)))));
alir_baris = 4169;
(void)(((((u_seq_id)))) = ((((alir_addsub(u_seq_id, (int64_t)0, 1LL))))));
alir_baris = 4170;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(void)(({ ")))))))))));
alir_baris = 4171;
(void)(((((u_emit_c_type(((((u_lhs_type))))))))));
alir_baris = 4172;
(void)(((((u_outs(((((((int64_t)(intptr_t)" *alir_p")))))))))));
alir_baris = 4173;
(void)(((((u_outnum(((((u_seq))))))))));
alir_baris = 4174;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = &(")))))))))));
alir_baris = 4175;
(void)(((((u_cap_emit(((((u_lhs_base)))), ((((u_lhs_len))))))))));
alir_baris = 4176;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); ")))))))))));
alir_baris = 4177;
(void)(((((u_emit_c_type(((((u_lhs_type))))))))));
alir_baris = 4178;
(void)(((((u_outs(((((((int64_t)(intptr_t)" alir_v")))))))))));
alir_baris = 4179;
(void)(((((u_outnum(((((u_seq))))))))));
alir_baris = 4180;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = (")))))))))));
alir_baris = 4181;
(void)(((((u_emit_expr())))));
alir_baris = 4182;
if ((alir_baris = 4182, ((((u_last_type) != (u_lhs_type)))))) {
alir_baris = 4183;
(void)(((((u_fail(((((((int64_t)(intptr_t)"assignment type mismatch\n")))))))))));
}
alir_baris = 4185;
(void)(((((u_outs(((((((int64_t)(intptr_t)"); *alir_p")))))))))));
alir_baris = 4186;
(void)(((((u_outnum(((((u_seq))))))))));
alir_baris = 4187;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = alir_v")))))))))));
alir_baris = 4188;
(void)(((((u_outnum(((((u_seq))))))))));
alir_baris = 4189;
(void)(((((u_outs(((((((int64_t)(intptr_t)"; (void)0; }));\n")))))))))));
alir_baris = 4190;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4191;
return ((((0LL))));
}
alir_baris = 4193;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(void)(")))))))))));
alir_baris = 4194;
(void)(((((u_emit_expr())))));
alir_baris = 4195;
(void)(((((u_lhs_type)))) = ((((u_last_type)))));
alir_baris = 4196;
(void)(((((u_plain_lhs)))) = ((((0LL)))));
alir_baris = 4197;
if ((alir_baris = 4197, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)))))) {
alir_baris = 4198;
if ((alir_baris = 4198, ((((u_last_plain_name >= 0LL)) && ((u_lhs_type) == (1LL)) && ({ int64_t alir_e200_0 = (int64_t)(intptr_t)((u_lookup_sym(((((u_last_plain_name))))))); int64_t alir_e200_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e200_r = (alir_e200_0  == alir_e200_1); alir_e200_r; }))))) {
alir_baris = 4199;
(void)(((((u_plain_lhs)))) = ((((1LL)))));
alir_baris = 4200;
(void)(((((u_lhs_tok)))) = ((((u_last_plain_name)))));
}
alir_baris = 4202;
(void)(((((u_advance())))));
alir_baris = 4203;
if ((alir_baris = 4203, ((((u_last_lvalue) == (0LL)))))) {
alir_baris = 4204;
(void)(((((u_fail(((((((int64_t)(intptr_t)"invalid assignment target\n")))))))))));
}
alir_baris = 4206;
if ((alir_baris = 4206, ((({ int64_t alir_e201_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_lhs_type))))))); int64_t alir_e201_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e201_r = (alir_e201_0  == alir_e201_1); alir_e201_r; }))))) {
alir_baris = 4207;
(void)(((((u_fail(((((((int64_t)(intptr_t)"cannot assign to an array\n")))))))))));
}
alir_baris = 4209;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 4210;
(void)(((((u_rhs_start)))) = ((((u_tpos)))));
alir_baris = 4211;
(void)(((((u_step)))) = ((((0LL)))));
alir_baris = 4212;
if ((alir_baris = 4212, ((((u_plain_lhs) == (1LL)))))) {
alir_baris = 4213;
(void)(((((u_step)))) = ((((u_counter_step())))));
}
alir_baris = 4215;
if ((alir_baris = 4215, ((((u_step) == (1LL)))))) {
alir_baris = 4216;
(void)(((((u_saved_fast)))) = ((((u_fast_mode)))));
alir_baris = 4217;
(void)(((((u_fast_mode)))) = ((((1LL)))));
alir_baris = 4218;
(void)(((((u_emit_expr())))));
alir_baris = 4219;
(void)(((((u_fast_mode)))) = ((((u_saved_fast)))));
} else {
alir_baris = 4221;
(void)(((((u_emit_expr())))));
}
alir_baris = 4223;
if ((alir_baris = 4223, ((((u_last_type) != (u_lhs_type)))))) {
alir_baris = 4224;
(void)(((((u_fail(((((((int64_t)(intptr_t)"assignment type mismatch\n")))))))))));
}
alir_baris = 4226;
if ((alir_baris = 4226, ((((u_plain_lhs) == (1LL)))))) {
alir_baris = 4227;
if ((alir_baris = 4227, ((({ int64_t alir_e202_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_rhs_start)))), ((((25LL))))))); int64_t alir_e202_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e202_r = (alir_e202_0  == alir_e202_1); alir_e202_r; }))))) {
alir_baris = 4228;
(void)(((((u_rng_set(((((u_lhs_tok)))), ((((u_rng_last))))))))));
} else {
alir_baris = 4230;
(void)(((((u_rng_unset(((((u_lhs_tok))))))))));
}
alir_baris = 4232;
(void)(((((u_lp_drop(((((u_lhs_tok))))))))));
}
}
alir_baris = 4235;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4236;
(void)(((((u_outs(((((((int64_t)(intptr_t)");\n")))))))))));
alir_baris = 4237;
return ((((0LL))));
    return 0;
}

int64_t u_emit_block_body(void) {
alir_baris = 4241;
int64_t u_entered = 0;
alir_baris = 4242;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4243;
(void)(((((u_entered)))) = ((((0LL)))));
alir_baris = 4244;
if ((alir_baris = 4244, ((((u_shared_scope) == (0LL)))))) {
alir_baris = 4245;
(void)(((((u_enter_scope())))));
alir_baris = 4246;
(void)(((((u_entered)))) = ((((1LL)))));
} else {
alir_baris = 4248;
(void)(((((u_shared_scope)))) = ((((0LL)))));
}
alir_baris = 4250;
while ((alir_baris = 4250, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 4251;
(void)(((((u_emit_stmt())))));
}
alir_baris = 4253;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 4254;
if ((alir_baris = 4254, ((((u_entered) == (1LL)))))) {
alir_baris = 4255;
(void)(((((u_leave_scope())))));
}
alir_baris = 4257;
return ((((0LL))));
    return 0;
}

int64_t u_emit_if(void) {
alir_baris = 4260;
int64_t u_is_const = 0;
alir_baris = 4261;
int64_t u_cval = 0;
alir_baris = 4262;
int64_t u_p = 0;
alir_baris = 4263;
int64_t u_ln = 0;
alir_baris = 4264;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 4265;
(void)(((((u_advance())))));
alir_baris = 4266;
(void)(((((u_expect(((((18LL))))))))));
alir_baris = 4267;
(void)(((((u_is_const)))) = ((((0LL)))));
alir_baris = 4268;
(void)(((((u_cval)))) = ((((0LL)))));
alir_baris = 4269;
(void)(((((u_cc_ok)))) = ((((1LL)))));
alir_baris = 4270;
(void)(((((u_p)))) = ((((u_cc_expr(((((u_tpos))))))))));
alir_baris = 4271;
if ((alir_baris = 4271, ((((u_cc_ok) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_p))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (19LL)))))) {
alir_baris = 4272;
(void)(((((u_is_const)))) = ((((1LL)))));
alir_baris = 4273;
(void)(((((u_cval)))) = ((((u_cc_val)))));
}
alir_baris = 4275;
if ((alir_baris = 4275, ((((u_is_const) == (1LL)))))) {
alir_baris = 4276;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
alir_baris = 4277;
(void)(((((u_emit_expr())))));
alir_baris = 4278;
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"if condition must be int or bool\n")))))))))));
alir_baris = 4279;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4280;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
alir_baris = 4281;
if ((alir_baris = 4281, ((((u_cval) != (0LL)))))) {
alir_baris = 4282;
(void)(((((u_outs(((((((int64_t)(intptr_t)"{\n")))))))))));
alir_baris = 4283;
(void)(((((u_emit_block_body())))));
alir_baris = 4284;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
alir_baris = 4285;
if ((alir_baris = 4285, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL)))))) {
alir_baris = 4286;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
alir_baris = 4287;
(void)(((((u_advance())))));
alir_baris = 4288;
if ((alir_baris = 4288, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL)))))) {
alir_baris = 4289;
(void)(((((u_emit_if())))));
} else {
alir_baris = 4291;
(void)(((((u_emit_block_body())))));
}
alir_baris = 4293;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
}
} else {
alir_baris = 4296;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)0, 1LL))))));
alir_baris = 4297;
(void)(((((u_emit_block_body())))));
alir_baris = 4298;
(void)(((((u_sink)))) = ((((alir_addsub(u_sink, (int64_t)1, 1LL))))));
alir_baris = 4300;
(void)(((((u_rng_clear())))));
alir_baris = 4301;
if ((alir_baris = 4301, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL)))))) {
alir_baris = 4302;
(void)(((((u_advance())))));
alir_baris = 4303;
if ((alir_baris = 4303, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL)))))) {
alir_baris = 4304;
(void)(((((u_emit_if())))));
} else {
alir_baris = 4306;
(void)(((((u_outs(((((((int64_t)(intptr_t)"{\n")))))))))));
alir_baris = 4307;
(void)(((((u_emit_block_body())))));
alir_baris = 4308;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
}
}
}
alir_baris = 4312;
(void)(((((u_rng_clear())))));
alir_baris = 4313;
return ((((0LL))));
}
alir_baris = 4315;
(void)(((((u_outs(((((((int64_t)(intptr_t)"if (")))))))))));
alir_baris = 4316;
if ((alir_baris = 4316, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4317;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(alir_baris = ")))))))))));
alir_baris = 4318;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 4319;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
}
alir_baris = 4321;
(void)(((((u_emit_expr())))));
alir_baris = 4322;
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"if condition must be int or bool\n")))))))))));
alir_baris = 4323;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4324;
if ((alir_baris = 4324, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4325;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
}
alir_baris = 4327;
(void)(((((u_outs(((((((int64_t)(intptr_t)") {\n")))))))))));
alir_baris = 4328;
(void)(((((u_emit_block_body())))));
alir_baris = 4329;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}")))))))))));
alir_baris = 4331;
(void)(((((u_rng_clear())))));
alir_baris = 4332;
if ((alir_baris = 4332, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (33LL)))))) {
alir_baris = 4333;
(void)(((((u_advance())))));
alir_baris = 4334;
if ((alir_baris = 4334, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (32LL)))))) {
alir_baris = 4335;
(void)(((((u_outs(((((((int64_t)(intptr_t)" else ")))))))))));
alir_baris = 4336;
(void)(((((u_emit_if())))));
} else {
alir_baris = 4338;
(void)(((((u_outs(((((((int64_t)(intptr_t)" else {\n")))))))))));
alir_baris = 4339;
(void)(((((u_emit_block_body())))));
alir_baris = 4340;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}")))))))))));
}
}
alir_baris = 4343;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\n")))))))))));
alir_baris = 4344;
(void)(((((u_rng_clear())))));
alir_baris = 4345;
return ((((0LL))));
    return 0;
}

int64_t u_emit_while(void) {
alir_baris = 4348;
int64_t u_pushed = 0;
alir_baris = 4349;
int64_t u_guarded = 0;
alir_baris = 4350;
int64_t u_ln = 0;
alir_baris = 4351;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 4352;
(void)(((((u_pushed)))) = ((((u_lp_enter())))));
alir_baris = 4353;
(void)(((((u_guarded)))) = ((((u_lp_guard_push())))));
alir_baris = 4356;
(void)(((((u_rng_clear())))));
alir_baris = 4357;
(void)(((((u_advance())))));
alir_baris = 4358;
(void)(((((u_expect(((((18LL))))))))));
alir_baris = 4359;
(void)(((((u_outs(((((((int64_t)(intptr_t)"while (")))))))))));
alir_baris = 4360;
if ((alir_baris = 4360, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4361;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(alir_baris = ")))))))))));
alir_baris = 4362;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 4363;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
}
alir_baris = 4365;
(void)(((((u_emit_expr())))));
alir_baris = 4366;
(void)(((((u_need_cond(((((((int64_t)(intptr_t)"while condition must be int or bool\n")))))))))));
alir_baris = 4367;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4368;
if ((alir_baris = 4368, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4369;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
}
alir_baris = 4371;
(void)(((((u_outs(((((((int64_t)(intptr_t)") {\n")))))))))));
alir_baris = 4372;
if ((alir_baris = 4372, ((((u_guarded) == (1LL)) && ((u_lp_count > 0LL)))))) {
alir_baris = 4373;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
}
alir_baris = 4375;
(void)(((((u_rng_clear())))));
alir_baris = 4376;
(void)(((((u_emit_block_body())))));
alir_baris = 4377;
(void)(((((u_outs(((((((int64_t)(intptr_t)"}\n")))))))))));
alir_baris = 4378;
if ((alir_baris = 4378, ((((u_pushed) == (1LL)))))) {
alir_baris = 4379;
(void)(((((u_lp_count)))) = ((((alir_addsub(u_lp_count, (int64_t)1, 1LL))))));
}
alir_baris = 4381;
(void)(((((u_rng_clear())))));
alir_baris = 4382;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_reset(void) {
alir_baris = 4386;
(void)(((((u_itgt_len)))) = ((((0LL)))));
alir_baris = 4387;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_char(int64_t u_c) {
    (void)u_c;
alir_baris = 4391;
if ((alir_baris = 4391, ((((u_itgt_len >= 8192LL)))))) {
alir_baris = 4392;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer target too large\n")))))))))));
}
alir_baris = 4394;
(void)(({ int64_t *alir_p203 = &(((((u_itgt[alir_idx((int64_t)(((((u_itgt_len))))), (int64_t)(sizeof(u_itgt)/sizeof(u_itgt[0])))]))))); int64_t alir_v203 = (((((u_c))))); *alir_p203 = alir_v203; (void)0; }));
alir_baris = 4395;
(void)(((((u_itgt_len)))) = ((((alir_addsub(u_itgt_len, (int64_t)0, 1LL))))));
alir_baris = 4396;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_text(int64_t u_s) {
    (void)u_s;
alir_baris = 4400;
int64_t u_k = 0;
alir_baris = 4401;
int64_t u_len = 0;
alir_baris = 4402;
int64_t u_c = 0;
alir_baris = 4403;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4404;
(void)(((((u_len)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_s)))))))))));
alir_baris = 4405;
while ((alir_baris = 4405, ((((u_k < u_len)))))) {
alir_baris = 4406;
(void)(((((u_c)))) = ((((alir_byte_teks((const char *)(intptr_t)(((((u_s))))), (int64_t)(((((u_k)))))))))));
alir_baris = 4407;
(void)(((((u_itgt_char(((((u_c))))))))));
alir_baris = 4408;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4410;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_raw(int64_t u_idx) {
    (void)u_idx;
alir_baris = 4414;
int64_t u_k = 0;
alir_baris = 4415;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4416;
while ((alir_baris = 4416, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 4417;
(void)(((((u_itgt_char(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 4418;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4420;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_tok(int64_t u_idx) {
    (void)u_idx;
alir_baris = 4424;
(void)(((((u_itgt_char(((((117LL))))))))));
alir_baris = 4425;
(void)(((((u_itgt_char(((((95LL))))))))));
alir_baris = 4426;
(void)(((((u_itgt_raw(((((u_idx))))))))));
alir_baris = 4427;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_num(int64_t u_value) {
    (void)u_value;
alir_baris = 4431;
int64_t u_d[32LL] = {0};
alir_baris = 4432;
int64_t u_cnt = 0;
alir_baris = 4433;
(void)(((((u_cnt)))) = ((((0LL)))));
alir_baris = 4434;
if ((alir_baris = 4434, ((((u_value) == (0LL)))))) {
alir_baris = 4435;
(void)(((((u_itgt_char(((((48LL))))))))));
alir_baris = 4436;
return ((((0LL))));
}
alir_baris = 4438;
while ((alir_baris = 4438, ((((u_value > 0LL)))))) {
alir_baris = 4439;
(void)(({ int64_t *alir_p204 = &(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))); int64_t alir_v204 = (((((alir_addsub(48LL, (int64_t)0, (((((alir_muldivmod(u_value, (int64_t)2, 10LL)))))))))))); *alir_p204 = alir_v204; (void)0; }));
alir_baris = 4440;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)0, 1LL))))));
alir_baris = 4441;
(void)(((((u_value)))) = ((((alir_muldivmod(u_value, (int64_t)1, 10LL))))));
}
alir_baris = 4443;
while ((alir_baris = 4443, ((((u_cnt > 0LL)))))) {
alir_baris = 4444;
(void)(((((u_cnt)))) = ((((alir_addsub(u_cnt, (int64_t)1, 1LL))))));
alir_baris = 4445;
(void)(((((u_itgt_char(((((u_d[alir_idx((int64_t)(((((u_cnt))))), (int64_t)(sizeof(u_d)/sizeof(u_d[0])))]))))))))));
}
alir_baris = 4447;
return ((((0LL))));
    return 0;
}

int64_t u_itgt_emit(void) {
alir_baris = 4451;
int64_t u_k = 0;
alir_baris = 4452;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4453;
while ((alir_baris = 4453, ((((u_k < u_itgt_len)))))) {
alir_baris = 4454;
(void)(((((u_outc(((((u_itgt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_itgt)/sizeof(u_itgt[0])))]))))))))));
alir_baris = 4455;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4457;
return ((((0LL))));
    return 0;
}

int64_t u_init_value(int64_t u_ty) {
    (void)u_ty;
alir_baris = 4461;
int64_t u_sid = 0;
alir_baris = 4462;
int64_t u_fields = 0;
alir_baris = 4463;
int64_t u_k = 0;
alir_baris = 4464;
int64_t u_saved = 0;
alir_baris = 4465;
int64_t u_fslot = 0;
alir_baris = 4466;
int64_t u_more = 0;
alir_baris = 4467;
if ((alir_baris = 4467, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4468;
if ((alir_baris = 4468, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4469;
(void)(((((u_sid)))) = ((((alir_addsub(u_ty, (int64_t)1, 100LL))))));
alir_baris = 4470;
(void)(((((u_fields)))) = ((((u_st_field_n[alir_idx((int64_t)(((((u_sid))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))])))));
alir_baris = 4471;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4472;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4473;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4474;
if ((alir_baris = 4474, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4475;
(void)(((((u_more)))) = ((((0LL)))));
}
alir_baris = 4477;
while ((alir_baris = 4477, ((((u_more) == (1LL)))))) {
alir_baris = 4478;
if ((alir_baris = 4478, ((((u_k >= u_fields)))))) {
alir_baris = 4479;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many initializers for struct\n")))))))))));
}
alir_baris = 4481;
(void)(((((u_saved)))) = ((((u_itgt_len)))));
alir_baris = 4482;
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)".alir_f_")))))))))));
alir_baris = 4483;
(void)(((((u_itgt_raw(((((u_st_field_tok[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_sid, (int64_t)0, 32LL), (int64_t)0, u_k)))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))]))))))))));
alir_baris = 4484;
(void)(((((u_fslot)))) = ((((alir_addsub(alir_muldivmod(u_sid, (int64_t)0, 32LL), (int64_t)0, u_k))))));
alir_baris = 4485;
(void)(((((u_init_value(((((u_st_field_ty[alir_idx((int64_t)(((((u_fslot))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))]))))))))));
alir_baris = 4486;
(void)(((((u_itgt_len)))) = ((((u_saved)))));
alir_baris = 4487;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
alir_baris = 4488;
if ((alir_baris = 4488, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4489;
(void)(((((u_advance())))));
alir_baris = 4490;
if ((alir_baris = 4490, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4491;
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
alir_baris = 4494;
(void)(((((u_more)))) = ((((0LL)))));
}
}
alir_baris = 4497;
(void)(((((u_expect(((((21LL))))))))));
} else {
alir_baris = 4499;
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}
} else {
alir_baris = 4502;
(void)(((((u_itgt_emit())))));
alir_baris = 4503;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 4504;
(void)(((((u_emit_expr())))));
alir_baris = 4505;
if ((alir_baris = 4505, ((((u_last_type) != (u_ty)))))) {
alir_baris = 4506;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
alir_baris = 4508;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4510;
return ((((0LL))));
    return 0;
}

int64_t u_init_array(int64_t u_ty, int64_t u_size) {
    (void)u_ty;
    (void)u_size;
alir_baris = 4514;
int64_t u_k = 0;
alir_baris = 4515;
int64_t u_saved = 0;
alir_baris = 4516;
int64_t u_elem = 0;
alir_baris = 4517;
int64_t u_more = 0;
alir_baris = 4518;
(void)(((((u_elem)))) = ((((u_array_element_type(((((u_ty))))))))));
alir_baris = 4519;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4520;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4521;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4522;
if ((alir_baris = 4522, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4523;
(void)(((((u_more)))) = ((((0LL)))));
}
alir_baris = 4525;
while ((alir_baris = 4525, ((((u_more) == (1LL)))))) {
alir_baris = 4526;
if ((alir_baris = 4526, ((((u_k >= u_size)))))) {
alir_baris = 4527;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many initializers for array\n")))))))))));
}
alir_baris = 4529;
(void)(((((u_saved)))) = ((((u_itgt_len)))));
alir_baris = 4530;
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)"[")))))))))));
alir_baris = 4531;
(void)(((((u_itgt_num(((((u_k))))))))));
alir_baris = 4532;
(void)(((((u_itgt_text(((((((int64_t)(intptr_t)"]")))))))))));
alir_baris = 4533;
(void)(((((u_init_value(((((u_elem))))))))));
alir_baris = 4534;
(void)(((((u_itgt_len)))) = ((((u_saved)))));
alir_baris = 4535;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
alir_baris = 4536;
if ((alir_baris = 4536, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4537;
(void)(((((u_advance())))));
alir_baris = 4538;
if ((alir_baris = 4538, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4539;
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
alir_baris = 4542;
(void)(((((u_more)))) = ((((0LL)))));
}
}
alir_baris = 4545;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 4546;
return ((((0LL))));
    return 0;
}

int64_t u_emit_state_decl(int64_t u_top) {
    (void)u_top;
alir_baris = 4550;
int64_t u_name_idx = 0;
alir_baris = 4551;
int64_t u_size_val = 0;
alir_baris = 4552;
int64_t u_ty = 0;
alir_baris = 4553;
int64_t u_base_ty = 0;
alir_baris = 4554;
int64_t u_has_list = 0;
alir_baris = 4555;
int64_t u_init_start = 0;
alir_baris = 4556;
(void)(((((u_advance())))));
alir_baris = 4557;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4558;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4559;
(void)(((((u_expect(((((26LL))))))))));
alir_baris = 4560;
(void)(((((u_ty)))) = ((((u_parse_type())))));
alir_baris = 4561;
(void)(((((u_base_ty)))) = ((((u_ty)))));
alir_baris = 4562;
(void)(((((u_size_val)))) = ((((0LL)))));
alir_baris = 4563;
if ((alir_baris = 4563, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL)))))) {
alir_baris = 4564;
if ((alir_baris = 4564, ((((u_base_ty) == (1LL)))))) {
alir_baris = 4565;
(void)(((((u_ty)))) = ((((3LL)))));
} else if ((alir_baris = 4566, ((((u_base_ty >= 100LL)) && ((u_base_ty < 200LL)))))) {
alir_baris = 4567;
(void)(((((u_ty)))) = ((((alir_addsub(200LL, (int64_t)0, u_base_ty))))));
} else {
alir_baris = 4569;
(void)(((((u_fail(((((((int64_t)(intptr_t)"arrays must hold int or struct\n")))))))))));
}

alir_baris = 4571;
(void)(((((u_advance())))));
alir_baris = 4572;
if ((alir_baris = 4572, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)))))) {
alir_baris = 4573;
if ((alir_baris = 4573, ((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))) || (((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))] <= 0LL)))))) {
alir_baris = 4574;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array size must be positive\n")))))))))));
}
alir_baris = 4576;
(void)(((((u_size_val)))) = ((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 4577;
(void)(((((u_advance())))));
alir_baris = 4578;
if ((alir_baris = 4578, ((((u_top) == (0LL)))))) {
alir_baris = 4579;
if ((alir_baris = 4579, ((((u_arr_count >= 256LL)))))) {
alir_baris = 4580;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arrays\n")))))))))));
}
alir_baris = 4582;
(void)(({ int64_t *alir_p205 = &(((((u_arr_idx[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))]))))); int64_t alir_v205 = (((((u_name_idx))))); *alir_p205 = alir_v205; (void)0; }));
alir_baris = 4583;
(void)(({ int64_t *alir_p206 = &(((((u_arr_size[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))]))))); int64_t alir_v206 = (((((u_size_val))))); *alir_p206 = alir_v206; (void)0; }));
alir_baris = 4584;
(void)(((((u_arr_count)))) = ((((alir_addsub(u_arr_count, (int64_t)0, 1LL))))));
}
} else {
alir_baris = 4587;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected array size\n")))))))))));
}
alir_baris = 4589;
(void)(((((u_expect(((((23LL))))))))));
}
alir_baris = 4591;
(void)(((((u_has_list)))) = ((((0LL)))));
alir_baris = 4592;
if ((alir_baris = 4592, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)) && ((u_tkind[alir_idx((int64_t)(((((alir_addsub(u_tpos, (int64_t)0, 1LL)))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4593;
(void)(((((u_has_list)))) = ((((1LL)))));
}
alir_baris = 4595;
if ((alir_baris = 4595, ((((u_top) == (0LL)))))) {
alir_baris = 4596;
(void)(((((u_bind_sym(((((u_name_idx)))), ((((u_ty))))))))));
alir_baris = 4597;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 4598;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 4599;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 4600;
if ((alir_baris = 4600, ((({ int64_t alir_e207_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e207_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e207_r = (alir_e207_0  == alir_e207_1); alir_e207_r; }))))) {
alir_baris = 4601;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[")))))))))));
alir_baris = 4602;
(void)(((((u_outn(((((u_size_val))))))))));
alir_baris = 4603;
(void)(((((u_outs(((((((int64_t)(intptr_t)"] = {0}")))))))))));
} else if ((alir_baris = 4604, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4605;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = {0}")))))))))));
} else {
alir_baris = 4607;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = 0")))))))))));
}

alir_baris = 4609;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4611;
if ((alir_baris = 4611, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (27LL)))))) {
alir_baris = 4612;
if ((alir_baris = 4612, ((((u_top) == (1LL)))))) {
alir_baris = 4613;
(void)(((((u_last_name)))) = ((((u_name_idx)))));
alir_baris = 4614;
return ((((1LL))));
}
alir_baris = 4616;
(void)(((((u_advance())))));
alir_baris = 4617;
(void)(((((u_init_start)))) = ((((u_tpos)))));
alir_baris = 4618;
if ((alir_baris = 4618, ((((u_has_list) == (1LL)))))) {
alir_baris = 4619;
(void)(((((u_itgt_reset())))));
alir_baris = 4620;
(void)(((((u_itgt_tok(((((u_name_idx))))))))));
alir_baris = 4621;
if ((alir_baris = 4621, ((({ int64_t alir_e208_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e208_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e208_r = (alir_e208_0  == alir_e208_1); alir_e208_r; }))))) {
alir_baris = 4622;
(void)(((((u_init_array(((((u_ty)))), ((((u_size_val))))))))));
} else if ((alir_baris = 4623, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4624;
(void)(((((u_init_value(((((u_ty))))))))));
} else {
alir_baris = 4626;
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}

alir_baris = 4628;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4629;
return ((((0LL))));
}
alir_baris = 4631;
if ((alir_baris = 4631, ((({ int64_t alir_e209_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e209_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e209_r = (alir_e209_0  == alir_e209_1); alir_e209_r; }))))) {
alir_baris = 4632;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array initializer must be a list\n")))))))))));
}
alir_baris = 4634;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 4635;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 4636;
(void)(((((u_emit_expr())))));
alir_baris = 4637;
if ((alir_baris = 4637, ((((u_last_type) != (u_ty)))))) {
alir_baris = 4638;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
alir_baris = 4640;
if ((alir_baris = 4640, ((((u_ty) == (1LL)) && ((u_name_idx >= 0LL)))))) {
alir_baris = 4641;
if ((alir_baris = 4641, ((({ int64_t alir_e210_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_init_start)))), ((((25LL))))))); int64_t alir_e210_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e210_r = (alir_e210_0  == alir_e210_1); alir_e210_r; }))))) {
alir_baris = 4642;
(void)(((((u_rng_set(((((u_name_idx)))), ((((u_rng_last))))))))));
} else {
alir_baris = 4644;
(void)(((((u_rng_unset(((((u_name_idx))))))))));
}
}
alir_baris = 4647;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4648;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4649;
return ((((0LL))));
}
alir_baris = 4651;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4652;
return ((((0LL))));
    return 0;
}

int64_t u_emit_top_state(void) {
alir_baris = 4656;
int64_t u_has_init = 0;
alir_baris = 4657;
int64_t u_ty = 0;
alir_baris = 4658;
int64_t u_init_start = 0;
alir_baris = 4659;
int64_t u_ln = 0;
alir_baris = 4660;
(void)(((((u_ln)))) = ((((u_tline[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tline)/sizeof(u_tline[0])))])))));
alir_baris = 4661;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4662;
(void)(((((u_has_init)))) = ((((u_emit_state_decl(((((1LL))))))))));
alir_baris = 4663;
if ((alir_baris = 4663, ((((u_has_init) == (1LL)))))) {
alir_baris = 4664;
(void)(((((u_ty)))) = ((((u_lookup_sym(((((u_last_name))))))))));
alir_baris = 4665;
(void)(((((u_target)))) = ((((1LL)))));
alir_baris = 4666;
(void)(((((u_advance())))));
alir_baris = 4667;
if ((alir_baris = 4667, ((((u_fast_mode) == (0LL)))))) {
alir_baris = 4668;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_baris = ")))))))))));
alir_baris = 4669;
(void)(((((u_outnum(((((u_ln))))))))));
alir_baris = 4670;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4672;
if ((alir_baris = 4672, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4673;
(void)(((((u_itgt_reset())))));
alir_baris = 4674;
(void)(((((u_itgt_tok(((((u_last_name))))))))));
alir_baris = 4675;
if ((alir_baris = 4675, ((({ int64_t alir_e211_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e211_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e211_r = (alir_e211_0  == alir_e211_1); alir_e211_r; }))))) {
alir_baris = 4676;
(void)(((((({ int64_t alir_q212_0 = ((((u_ty)))); int64_t alir_q212_1 = ((((u_array_size_of(((((u_last_name))))))))); u_init_array(alir_q212_0, alir_q212_1); }))))));
} else if ((alir_baris = 4677, ((((u_ty >= 100LL)) && ((u_ty < 200LL)))))) {
alir_baris = 4678;
(void)(((((u_init_value(((((u_ty))))))))));
} else {
alir_baris = 4680;
(void)(((((u_fail(((((((int64_t)(intptr_t)"scalar initializer cannot be a list\n")))))))))));
}

alir_baris = 4682;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4683;
return ((((0LL))));
}
alir_baris = 4685;
if ((alir_baris = 4685, ((({ int64_t alir_e213_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e213_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e213_r = (alir_e213_0  == alir_e213_1); alir_e213_r; }))))) {
alir_baris = 4686;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array initializer must be a list\n")))))))))));
}
alir_baris = 4688;
(void)(((((u_outtok(((((u_last_name))))))))));
alir_baris = 4689;
(void)(((((u_outs(((((((int64_t)(intptr_t)" = ")))))))))));
alir_baris = 4690;
(void)(((((u_init_start)))) = ((((u_tpos)))));
alir_baris = 4691;
(void)(((((u_emit_expr())))));
alir_baris = 4692;
if ((alir_baris = 4692, ((((u_last_type) != (u_ty)))))) {
alir_baris = 4693;
(void)(((((u_fail(((((((int64_t)(intptr_t)"initializer type mismatch\n")))))))))));
}
alir_baris = 4695;
if ((alir_baris = 4695, ((((u_ty) == (1LL)) && ((u_last_name >= 0LL)))))) {
alir_baris = 4696;
if ((alir_baris = 4696, ((({ int64_t alir_e214_0 = (int64_t)(intptr_t)((u_rng_const_until(((((u_init_start)))), ((((25LL))))))); int64_t alir_e214_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e214_r = (alir_e214_0  == alir_e214_1); alir_e214_r; }))))) {
alir_baris = 4697;
(void)(((((u_rng_set(((((u_last_name)))), ((((u_rng_last))))))))));
} else {
alir_baris = 4699;
(void)(((((u_rng_unset(((((u_last_name))))))))));
}
}
alir_baris = 4702;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 4703;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
}
alir_baris = 4705;
return ((((0LL))));
    return 0;
}

int64_t u_parse_signature(int64_t u_mode) {
    (void)u_mode;
alir_baris = 4709;
int64_t u_name_idx = 0;
alir_baris = 4710;
int64_t u_p_idx = 0;
alir_baris = 4711;
int64_t u_ty = 0;
alir_baris = 4712;
int64_t u_k = 0;
alir_baris = 4713;
(void)(((((u_advance())))));
alir_baris = 4714;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4715;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4716;
(void)(((((u_expect(((((18LL))))))))));
alir_baris = 4717;
(void)(((((u_param_count)))) = ((((0LL)))));
alir_baris = 4718;
if ((alir_baris = 4718, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (19LL)))))) {
alir_baris = 4719;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4720;
while ((alir_baris = 4720, ((((u_more) == (1LL)))))) {
alir_baris = 4721;
if ((alir_baris = 4721, ((((u_param_count >= 16LL)))))) {
alir_baris = 4722;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many parameters\n")))))))))));
}
alir_baris = 4724;
(void)(((((u_p_idx)))) = ((((u_tpos)))));
alir_baris = 4725;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4726;
(void)(((((u_ty)))) = ((((1LL)))));
alir_baris = 4727;
if ((alir_baris = 4727, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (26LL)))))) {
alir_baris = 4728;
(void)(((((u_advance())))));
alir_baris = 4729;
(void)(((((u_ty)))) = ((((u_parse_type())))));
}
alir_baris = 4731;
(void)(({ int64_t *alir_p215 = &(((((u_sig_pt[alir_idx((int64_t)(((((u_param_count))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))); int64_t alir_v215 = (((((u_ty))))); *alir_p215 = alir_v215; (void)0; }));
alir_baris = 4732;
(void)(({ int64_t *alir_p216 = &(((((u_params[alir_idx((int64_t)(((((u_param_count))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))]))))); int64_t alir_v216 = (((((u_p_idx))))); *alir_p216 = alir_v216; (void)0; }));
alir_baris = 4733;
(void)(((((u_param_count)))) = ((((alir_addsub(u_param_count, (int64_t)0, 1LL))))));
alir_baris = 4734;
if ((alir_baris = 4734, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4735;
(void)(((((u_advance())))));
} else {
alir_baris = 4737;
(void)(((((u_more)))) = ((((0LL)))));
}
}
}
alir_baris = 4741;
(void)(((((u_expect(((((19LL))))))))));
alir_baris = 4742;
(void)(((((u_sig_ret)))) = ((((1LL)))));
alir_baris = 4743;
if ((alir_baris = 4743, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (28LL)))))) {
alir_baris = 4744;
(void)(((((u_advance())))));
alir_baris = 4745;
(void)(((((u_sig_ret)))) = ((((u_parse_type())))));
}
alir_baris = 4747;
if ((alir_baris = 4747, ((((u_mode) == (2LL)))))) {
alir_baris = 4748;
(void)(((((u_outs(((((((int64_t)(intptr_t)"extern ")))))))))));
}
alir_baris = 4750;
(void)(((((u_emit_c_type(((((u_sig_ret))))))))));
alir_baris = 4751;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 4752;
if ((alir_baris = 4752, ((((u_mode) == (2LL)))))) {
alir_baris = 4753;
(void)(((((u_outs(((((((int64_t)(intptr_t)"alir_ext_")))))))))));
}
alir_baris = 4755;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 4756;
(void)(((((u_outs(((((((int64_t)(intptr_t)"(")))))))))));
alir_baris = 4757;
if ((alir_baris = 4757, ((((u_param_count) == (0LL)))))) {
alir_baris = 4758;
(void)(((((u_outs(((((((int64_t)(intptr_t)"void")))))))))));
} else {
alir_baris = 4760;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4761;
while ((alir_baris = 4761, ((((u_k < u_param_count)))))) {
alir_baris = 4762;
if ((alir_baris = 4762, ((((u_k > 0LL)))))) {
alir_baris = 4763;
(void)(((((u_outs(((((((int64_t)(intptr_t)", ")))))))))));
}
alir_baris = 4765;
(void)(((((u_emit_c_type(((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))))))));
alir_baris = 4766;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 4767;
(void)(((((u_outtok(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))]))))))))));
alir_baris = 4768;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
}
alir_baris = 4771;
(void)(((((u_outs(((((((int64_t)(intptr_t)")")))))))))));
alir_baris = 4772;
if ((alir_baris = 4772, ((((u_mode) == (2LL)))))) {
alir_baris = 4773;
(void)(((((u_sig_extern)))) = ((((1LL)))));
alir_baris = 4774;
(void)(((((u_fn_register(((((u_name_idx)))), ((((u_sig_ret)))), ((((u_param_count))))))))));
alir_baris = 4775;
(void)(((((u_outs(((((((int64_t)(intptr_t)" __asm__(\"")))))))))));
alir_baris = 4776;
(void)(((((u_outraw(((((u_name_idx))))))))));
alir_baris = 4777;
(void)(((((u_outs(((((((int64_t)(intptr_t)"\");\n")))))))))));
} else if ((alir_baris = 4778, ((((u_mode) == (1LL)))))) {
alir_baris = 4779;
(void)(((((u_sig_extern)))) = ((((0LL)))));
alir_baris = 4780;
(void)(((((u_fn_register(((((u_name_idx)))), ((((u_sig_ret)))), ((((u_param_count))))))))));
alir_baris = 4781;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
} else {
alir_baris = 4783;
(void)(((((u_outs(((((((int64_t)(intptr_t)" {\n")))))))))));
}

alir_baris = 4785;
return ((((0LL))));
    return 0;
}

int64_t u_emit_function(void) {
alir_baris = 4788;
int64_t u_k = 0;
alir_baris = 4789;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4790;
(void)(((((u_parse_signature(((((0LL))))))))));
alir_baris = 4791;
(void)(((((u_rng_clear())))));
alir_baris = 4792;
(void)(((((u_lp_count)))) = ((((0LL)))));
alir_baris = 4793;
(void)(((((u_cur_ret)))) = ((((u_sig_ret)))));
alir_baris = 4794;
(void)(((((u_enter_scope())))));
alir_baris = 4795;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 4796;
while ((alir_baris = 4796, ((((u_k < u_param_count)))))) {
alir_baris = 4797;
(void)(((((u_bind_sym(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))])))), ((((u_sig_pt[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_sig_pt)/sizeof(u_sig_pt[0])))]))))))))));
alir_baris = 4798;
(void)(((((u_outs(((((((int64_t)(intptr_t)"    (void)")))))))))));
alir_baris = 4799;
(void)(((((u_outtok(((((u_params[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_params)/sizeof(u_params[0])))]))))))))));
alir_baris = 4800;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4801;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 4803;
(void)(((((u_shared_scope)))) = ((((1LL)))));
alir_baris = 4804;
(void)(((((u_emit_block_body())))));
alir_baris = 4805;
(void)(((((u_outs(((((((int64_t)(intptr_t)"    return ")))))))))));
alir_baris = 4806;
if ((alir_baris = 4806, ((((u_sig_ret >= 100LL)) && ((u_sig_ret < 200LL)))))) {
alir_baris = 4807;
(void)(((((u_outc(((((40LL))))))))));
alir_baris = 4808;
(void)(((((u_emit_c_type(((((u_sig_ret))))))))));
alir_baris = 4809;
(void)(((((u_outs(((((((int64_t)(intptr_t)"){0}")))))))))));
} else {
alir_baris = 4811;
(void)(((((u_outs(((((((int64_t)(intptr_t)"0")))))))))));
}
alir_baris = 4813;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n}\n\n")))))))))));
alir_baris = 4814;
(void)(((((u_leave_scope())))));
alir_baris = 4815;
(void)(((((u_rng_clear())))));
alir_baris = 4816;
(void)(((((u_lp_count)))) = ((((0LL)))));
alir_baris = 4817;
(void)(((((u_cur_ret)))) = ((((1LL)))));
alir_baris = 4818;
return ((((0LL))));
    return 0;
}

int64_t u_scan_enums(void) {
alir_baris = 4821;
int64_t u_depth = 0;
alir_baris = 4822;
int64_t u_name_idx = 0;
alir_baris = 4823;
int64_t u_var_idx = 0;
alir_baris = 4824;
int64_t u_more = 0;
alir_baris = 4825;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4826;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4827;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 4828;
while ((alir_baris = 4828, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4829;
if ((alir_baris = 4829, ((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (42LL)))))) {
alir_baris = 4830;
(void)(((((u_advance())))));
alir_baris = 4831;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4832;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4833;
if ((alir_baris = 4833, (((({ int64_t alir_c217_0 = (u_enum_slot(((((u_name_idx)))))); int64_t alir_c217_1 = (0LL); (alir_c217_0  >= alir_c217_1); })))))) {
alir_baris = 4834;
(void)(((((u_fail(((((((int64_t)(intptr_t)"type already declared\n")))))))))));
}
alir_baris = 4836;
if ((alir_baris = 4836, ((((u_en_count >= 64LL)))))) {
alir_baris = 4837;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many enum types\n")))))))))));
}
alir_baris = 4839;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4840;
(void)(({ int64_t *alir_p218 = &(((((u_en_name[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_name)/sizeof(u_en_name[0])))]))))); int64_t alir_v218 = (((((u_name_idx))))); *alir_p218 = alir_v218; (void)0; }));
alir_baris = 4841;
(void)(({ int64_t *alir_p219 = &(((((u_en_pos[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_pos)/sizeof(u_en_pos[0])))]))))); int64_t alir_v219 = (((((u_name_idx))))); *alir_p219 = alir_v219; (void)0; }));
alir_baris = 4842;
(void)(({ int64_t *alir_p220 = &(((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))]))))); int64_t alir_v220 = (((((0LL))))); *alir_p220 = alir_v220; (void)0; }));
alir_baris = 4843;
(void)(((((u_more)))) = ((((1LL)))));
alir_baris = 4844;
while ((alir_baris = 4844, ((((u_more) == (1LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 4845;
(void)(((((u_var_idx)))) = ((((u_tpos)))));
alir_baris = 4846;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4847;
if ((alir_baris = 4847, (((({ int64_t alir_c221_0 = (u_enum_variant_slot(((((u_en_count)))), ((((u_var_idx)))))); int64_t alir_c221_1 = (0LL); (alir_c221_0  >= alir_c221_1); })))))) {
alir_baris = 4848;
(void)(((((u_fail(((((((int64_t)(intptr_t)"variant already declared\n")))))))))));
}
alir_baris = 4850;
if ((alir_baris = 4850, (((({ int64_t alir_c222_0 = (u_variant_enum(((((u_var_idx)))))); int64_t alir_c222_1 = (0LL); (alir_c222_0  >= alir_c222_1); })))))) {
alir_baris = 4851;
(void)(((((u_fail(((((((int64_t)(intptr_t)"variant already declared\n")))))))))));
}
alir_baris = 4853;
if ((alir_baris = 4853, ((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))] >= 32LL)))))) {
alir_baris = 4854;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many variants in enum\n")))))))))));
}
alir_baris = 4856;
(void)(({ int64_t *alir_p223 = &(((((u_en_var_tok[alir_idx((int64_t)(((((alir_addsub(alir_muldivmod(u_en_count, (int64_t)0, 32LL), (int64_t)0, u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))])))))), (int64_t)(sizeof(u_en_var_tok)/sizeof(u_en_var_tok[0])))]))))); int64_t alir_v223 = (((((u_var_idx))))); *alir_p223 = alir_v223; (void)0; }));
alir_baris = 4857;
(void)(({ int64_t *alir_p224 = &(((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))]))))); int64_t alir_v224 = (((((alir_addsub(u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))], (int64_t)0, 1LL)))))); *alir_p224 = alir_v224; (void)0; }));
alir_baris = 4858;
if ((alir_baris = 4858, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (24LL)))))) {
alir_baris = 4859;
(void)(((((u_advance())))));
alir_baris = 4860;
if ((alir_baris = 4860, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4861;
(void)(((((u_more)))) = ((((0LL)))));
}
} else {
alir_baris = 4864;
(void)(((((u_more)))) = ((((0LL)))));
}
}
alir_baris = 4867;
if ((alir_baris = 4867, ((((u_en_var_n[alir_idx((int64_t)(((((u_en_count))))), (int64_t)(sizeof(u_en_var_n)/sizeof(u_en_var_n[0])))]) == (0LL)))))) {
alir_baris = 4868;
(void)(((((u_fail(((((((int64_t)(intptr_t)"enum must have at least one variant\n")))))))))));
}
alir_baris = 4870;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 4871;
if ((alir_baris = 4871, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 4872;
(void)(((((u_advance())))));
}
alir_baris = 4874;
(void)(((((u_en_count)))) = ((((alir_addsub(u_en_count, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4875, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4876;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 4877;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4878, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4879;
if ((alir_baris = 4879, ((((u_depth > 0LL)))))) {
alir_baris = 4880;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
alir_baris = 4882;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4884;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
alir_baris = 4887;
return ((((0LL))));
    return 0;
}

int64_t u_scan_structs(void) {
alir_baris = 4891;
int64_t u_depth = 0;
alir_baris = 4892;
int64_t u_name_idx = 0;
alir_baris = 4893;
int64_t u_field_idx = 0;
alir_baris = 4894;
int64_t u_ty = 0;
alir_baris = 4895;
int64_t u_fslot = 0;
alir_baris = 4896;
int64_t u_base = 0;
alir_baris = 4897;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4898;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4899;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 4900;
while ((alir_baris = 4900, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4901;
if ((alir_baris = 4901, ((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (40LL)))))) {
alir_baris = 4902;
(void)(((((u_advance())))));
alir_baris = 4903;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 4904;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4905;
if ((alir_baris = 4905, (((({ int64_t alir_c225_0 = (u_struct_slot(((((u_name_idx)))))); int64_t alir_c225_1 = (0LL); (alir_c225_0  >= alir_c225_1); }))) || ((({ int64_t alir_c226_0 = (u_enum_slot(((((u_name_idx)))))); int64_t alir_c226_1 = (0LL); (alir_c226_0  >= alir_c226_1); })))))) {
alir_baris = 4906;
(void)(((((u_fail(((((((int64_t)(intptr_t)"type already declared\n")))))))))));
}
alir_baris = 4908;
if ((alir_baris = 4908, ((((u_st_count >= 64LL)))))) {
alir_baris = 4909;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many struct types\n")))))))))));
}
alir_baris = 4911;
(void)(((((u_expect(((((20LL))))))))));
alir_baris = 4912;
(void)(((((u_outs(((((((int64_t)(intptr_t)"typedef struct alir_st_")))))))))));
alir_baris = 4913;
(void)(((((u_outraw(((((u_name_idx))))))))));
alir_baris = 4914;
(void)(((((u_outs(((((((int64_t)(intptr_t)" {\n")))))))))));
alir_baris = 4915;
(void)(({ int64_t *alir_p227 = &(((((u_st_name[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_name)/sizeof(u_st_name[0])))]))))); int64_t alir_v227 = (((((u_name_idx))))); *alir_p227 = alir_v227; (void)0; }));
alir_baris = 4916;
(void)(({ int64_t *alir_p228 = &(((((u_st_pos[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_pos)/sizeof(u_st_pos[0])))]))))); int64_t alir_v228 = (((((u_name_idx))))); *alir_p228 = alir_v228; (void)0; }));
alir_baris = 4917;
(void)(({ int64_t *alir_p229 = &(((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]))))); int64_t alir_v229 = (((((0LL))))); *alir_p229 = alir_v229; (void)0; }));
alir_baris = 4918;
while ((alir_baris = 4918, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (21LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 4919;
(void)(((((u_field_idx)))) = ((((u_tpos)))));
alir_baris = 4920;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 4921;
(void)(((((u_fslot)))) = ((((u_struct_field_slot(((((u_st_count)))), ((((u_field_idx))))))))));
alir_baris = 4922;
if ((alir_baris = 4922, ((((u_fslot >= 0LL)))))) {
alir_baris = 4923;
(void)(((((u_fail(((((((int64_t)(intptr_t)"field already declared\n")))))))))));
}
alir_baris = 4925;
if ((alir_baris = 4925, ((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))] >= 32LL)))))) {
alir_baris = 4926;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many fields in struct\n")))))))))));
}
alir_baris = 4928;
(void)(((((u_expect(((((26LL))))))))));
alir_baris = 4929;
(void)(((((u_ty)))) = ((((u_parse_type())))));
alir_baris = 4930;
if ((alir_baris = 4930, ((((u_ty >= 100LL)) && ((alir_addsub(u_ty, (int64_t)1, 100LL)) == (u_st_count)))))) {
alir_baris = 4931;
(void)(((((u_fail(((((((int64_t)(intptr_t)"recursive struct field is not supported\n")))))))))));
}
alir_baris = 4933;
(void)(((((u_base)))) = ((((alir_addsub(alir_muldivmod(u_st_count, (int64_t)0, 32LL), (int64_t)0, u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]))))));
alir_baris = 4934;
(void)(({ int64_t *alir_p230 = &(((((u_st_field_tok[alir_idx((int64_t)(((((u_base))))), (int64_t)(sizeof(u_st_field_tok)/sizeof(u_st_field_tok[0])))]))))); int64_t alir_v230 = (((((u_field_idx))))); *alir_p230 = alir_v230; (void)0; }));
alir_baris = 4935;
(void)(({ int64_t *alir_p231 = &(((((u_st_field_ty[alir_idx((int64_t)(((((u_base))))), (int64_t)(sizeof(u_st_field_ty)/sizeof(u_st_field_ty[0])))]))))); int64_t alir_v231 = (((((u_ty))))); *alir_p231 = alir_v231; (void)0; }));
alir_baris = 4936;
(void)(({ int64_t *alir_p232 = &(((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]))))); int64_t alir_v232 = (((((alir_addsub(u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))], (int64_t)0, 1LL)))))); *alir_p232 = alir_v232; (void)0; }));
alir_baris = 4937;
(void)(((((u_outs(((((((int64_t)(intptr_t)"    ")))))))))));
alir_baris = 4938;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 4939;
(void)(((((u_outs(((((((int64_t)(intptr_t)" alir_f_")))))))))));
alir_baris = 4940;
(void)(((((u_outraw(((((u_field_idx))))))))));
alir_baris = 4941;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 4942;
(void)(((((u_expect(((((25LL))))))))));
}
alir_baris = 4944;
if ((alir_baris = 4944, ((((u_st_field_n[alir_idx((int64_t)(((((u_st_count))))), (int64_t)(sizeof(u_st_field_n)/sizeof(u_st_field_n[0])))]) == (0LL)))))) {
alir_baris = 4945;
(void)(((((u_fail(((((((int64_t)(intptr_t)"struct must have at least one field\n")))))))))));
}
alir_baris = 4947;
(void)(((((u_expect(((((21LL))))))))));
alir_baris = 4948;
if ((alir_baris = 4948, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 4949;
(void)(((((u_advance())))));
}
alir_baris = 4951;
(void)(((((u_outs(((((((int64_t)(intptr_t)"} alir_st_")))))))))));
alir_baris = 4952;
(void)(((((u_outraw(((((u_name_idx))))))))));
alir_baris = 4953;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n\n")))))))))));
alir_baris = 4954;
(void)(((((u_st_count)))) = ((((alir_addsub(u_st_count, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4955, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4956;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 4957;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4958, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4959;
if ((alir_baris = 4959, ((((u_depth > 0LL)))))) {
alir_baris = 4960;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
alir_baris = 4962;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4964;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
alir_baris = 4967;
return ((((0LL))));
    return 0;
}

int64_t u_scan_prototypes(void) {
alir_baris = 4971;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 4972;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 4973;
(void)(((((u_scan_depth)))) = ((((0LL)))));
alir_baris = 4974;
while ((alir_baris = 4974, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 4975;
if ((alir_baris = 4975, ((((u_scan_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (44LL)))))) {
alir_baris = 4976;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 4977;
if ((alir_baris = 4977, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (29LL)))))) {
alir_baris = 4978;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected fungsi after ekstern\n")))))))))));
}
alir_baris = 4980;
(void)(((((u_parse_signature(((((2LL))))))))));
} else if ((alir_baris = 4981, ((((u_scan_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (29LL)))))) {
alir_baris = 4982;
(void)(((((u_parse_signature(((((1LL))))))))));
} else if ((alir_baris = 4983, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 4984;
(void)(((((u_scan_depth)))) = ((((alir_addsub(u_scan_depth, (int64_t)0, 1LL))))));
alir_baris = 4985;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 4986, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 4987;
(void)(((((u_scan_depth)))) = ((((alir_addsub(u_scan_depth, (int64_t)1, 1LL))))));
alir_baris = 4988;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 4990;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}



}
alir_baris = 4993;
return ((((0LL))));
    return 0;
}

int64_t u_prescan_globals(void) {
alir_baris = 4997;
int64_t u_depth = 0;
alir_baris = 4998;
int64_t u_name_idx = 0;
alir_baris = 4999;
int64_t u_ty = 0;
alir_baris = 5000;
int64_t u_base_ty = 0;
alir_baris = 5001;
int64_t u_size_val = 0;
alir_baris = 5002;
(void)(((((u_target)))) = ((((0LL)))));
alir_baris = 5003;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 5004;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 5005;
while ((alir_baris = 5005, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 5006;
if ((alir_baris = 5006, ((((u_depth) == (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (30LL)))))) {
alir_baris = 5007;
(void)(((((u_advance())))));
alir_baris = 5008;
(void)(((((u_name_idx)))) = ((((u_tpos)))));
alir_baris = 5009;
(void)(((((u_expect(((((3LL))))))))));
alir_baris = 5010;
(void)(((((u_expect(((((26LL))))))))));
alir_baris = 5011;
(void)(((((u_ty)))) = ((((u_parse_type())))));
alir_baris = 5012;
(void)(((((u_base_ty)))) = ((((u_ty)))));
alir_baris = 5013;
(void)(((((u_size_val)))) = ((((0LL)))));
alir_baris = 5014;
if ((alir_baris = 5014, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (22LL)))))) {
alir_baris = 5015;
if ((alir_baris = 5015, ((((u_base_ty) == (1LL)))))) {
alir_baris = 5016;
(void)(((((u_ty)))) = ((((3LL)))));
} else if ((alir_baris = 5017, ((((u_base_ty >= 100LL)) && ((u_base_ty < 200LL)))))) {
alir_baris = 5018;
(void)(((((u_ty)))) = ((((alir_addsub(200LL, (int64_t)0, u_base_ty))))));
} else {
alir_baris = 5020;
(void)(((((u_fail(((((((int64_t)(intptr_t)"arrays must hold int or struct\n")))))))))));
}

alir_baris = 5022;
(void)(((((u_advance())))));
alir_baris = 5023;
if ((alir_baris = 5023, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (1LL)))))) {
alir_baris = 5024;
if ((alir_baris = 5024, ((((u_tmin[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tmin)/sizeof(u_tmin[0])))]) == (1LL))) || (((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))] <= 0LL)))))) {
alir_baris = 5025;
(void)(((((u_fail(((((((int64_t)(intptr_t)"array size must be positive\n")))))))))));
}
alir_baris = 5027;
(void)(((((u_size_val)))) = ((((u_tval[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tval)/sizeof(u_tval[0])))])))));
alir_baris = 5028;
(void)(((((u_advance())))));
} else {
alir_baris = 5030;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected array size\n")))))))))));
}
alir_baris = 5032;
(void)(((((u_expect(((((23LL))))))))));
}
alir_baris = 5034;
(void)(((((u_bind_sym(((((u_name_idx)))), ((((u_ty))))))))));
alir_baris = 5035;
if ((alir_baris = 5035, ((({ int64_t alir_e233_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e233_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e233_r = (alir_e233_0  == alir_e233_1); alir_e233_r; }))))) {
alir_baris = 5036;
if ((alir_baris = 5036, ((((u_arr_count >= 256LL)))))) {
alir_baris = 5037;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many arrays\n")))))))))));
}
alir_baris = 5039;
(void)(({ int64_t *alir_p234 = &(((((u_arr_idx[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_idx)/sizeof(u_arr_idx[0])))]))))); int64_t alir_v234 = (((((u_name_idx))))); *alir_p234 = alir_v234; (void)0; }));
alir_baris = 5040;
(void)(({ int64_t *alir_p235 = &(((((u_arr_size[alir_idx((int64_t)(((((u_arr_count))))), (int64_t)(sizeof(u_arr_size)/sizeof(u_arr_size[0])))]))))); int64_t alir_v235 = (((((u_size_val))))); *alir_p235 = alir_v235; (void)0; }));
alir_baris = 5041;
(void)(((((u_arr_count)))) = ((((alir_addsub(u_arr_count, (int64_t)0, 1LL))))));
}
alir_baris = 5043;
(void)(((((u_emit_c_type(((((u_ty))))))))));
alir_baris = 5044;
(void)(((((u_outs(((((((int64_t)(intptr_t)" ")))))))))));
alir_baris = 5045;
(void)(((((u_outtok(((((u_name_idx))))))))));
alir_baris = 5046;
if ((alir_baris = 5046, ((({ int64_t alir_e236_0 = (int64_t)(intptr_t)((u_is_array_type(((((u_ty))))))); int64_t alir_e236_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e236_r = (alir_e236_0  == alir_e236_1); alir_e236_r; }))))) {
alir_baris = 5047;
(void)(((((u_outs(((((((int64_t)(intptr_t)"[")))))))))));
alir_baris = 5048;
(void)(((((u_outn(((((u_size_val))))))))));
alir_baris = 5049;
(void)(((((u_outs(((((((int64_t)(intptr_t)"]")))))))))));
}
alir_baris = 5051;
(void)(((((u_outs(((((((int64_t)(intptr_t)";\n")))))))))));
alir_baris = 5052;
while ((alir_baris = 5052, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)))))) {
alir_baris = 5053;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
alir_baris = 5055;
if ((alir_baris = 5055, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 5056;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 5058, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 5059;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 5060;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5061, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 5062;
if ((alir_baris = 5062, ((((u_depth > 0LL)))))) {
alir_baris = 5063;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
}
alir_baris = 5065;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 5067;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}


}
alir_baris = 5070;
return ((((0LL))));
    return 0;
}

int64_t u_skip_struct(void) {
alir_baris = 5074;
int64_t u_depth = 0;
alir_baris = 5075;
(void)(((((u_depth)))) = ((((0LL)))));
alir_baris = 5076;
while ((alir_baris = 5076, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 5077;
if ((alir_baris = 5077, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (20LL)))))) {
alir_baris = 5078;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)0, 1LL))))));
alir_baris = 5079;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5080, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (21LL)))))) {
alir_baris = 5081;
if ((alir_baris = 5081, ((((u_depth <= 1LL)))))) {
alir_baris = 5082;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
alir_baris = 5083;
if ((alir_baris = 5083, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (25LL)))))) {
alir_baris = 5084;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
alir_baris = 5086;
return ((((0LL))));
}
alir_baris = 5088;
(void)(((((u_depth)))) = ((((alir_addsub(u_depth, (int64_t)1, 1LL))))));
alir_baris = 5089;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
} else {
alir_baris = 5091;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}

}
alir_baris = 5094;
return ((((0LL))));
    return 0;
}

int64_t u_skip_extern_decl(void) {
alir_baris = 5098;
(void)(((((u_advance())))));
alir_baris = 5099;
(void)(((((u_expect(((((29LL))))))))));
alir_baris = 5100;
while ((alir_baris = 5100, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (25LL)) && ((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (0LL)))))) {
alir_baris = 5101;
(void)(((((u_tpos)))) = ((((alir_addsub(u_tpos, (int64_t)0, 1LL))))));
}
alir_baris = 5103;
(void)(((((u_expect(((((25LL))))))))));
alir_baris = 5104;
return ((((0LL))));
    return 0;
}

int64_t u_valid_include(int64_t u_idx) {
    (void)u_idx;
alir_baris = 5108;
int64_t u_k = 0;
alir_baris = 5109;
int64_t u_c = 0;
alir_baris = 5110;
if ((alir_baris = 5110, ((((u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))]) == (0LL)))))) {
alir_baris = 5111;
return ((((0LL))));
}
alir_baris = 5113;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 5114;
while ((alir_baris = 5114, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 5115;
(void)(((((u_c)))) = ((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))])))));
alir_baris = 5116;
if ((alir_baris = 5116, ((((u_c <= 32LL))) || (((u_c > 126LL))) || (((u_c) == (62LL)))))) {
alir_baris = 5117;
return ((((0LL))));
}
alir_baris = 5119;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 5121;
return ((((1LL))));
    return 0;
}

int64_t u_emit_program(void) {
alir_baris = 5125;
(void)(((((u_tpos)))) = ((((0LL)))));
alir_baris = 5126;
(void)(((((u_inc_count)))) = ((((0LL)))));
alir_baris = 5127;
while ((alir_baris = 5127, ((((u_tpos >= 0LL)) && ((u_tpos < 262144LL)) && ((u_tkind[((((u_tpos))))]) != (0LL)))))) {
alir_baris = 5128;
if ((alir_baris = 5128, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (43LL)))))) {
alir_baris = 5129;
(void)(((((u_advance())))));
alir_baris = 5130;
if ((alir_baris = 5130, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) != (2LL)))))) {
alir_baris = 5131;
(void)(((((u_fail(((((((int64_t)(intptr_t)"expected header string after sertakan\n")))))))))));
}
alir_baris = 5133;
if ((alir_baris = 5133, ((({ int64_t alir_e237_0 = (int64_t)(intptr_t)((u_valid_include(((((u_tpos))))))); int64_t alir_e237_1 = (int64_t)(intptr_t)((0LL)); int64_t alir_e237_r = (alir_e237_0  == alir_e237_1); alir_e237_r; }))))) {
alir_baris = 5134;
(void)(((((u_fail(((((((int64_t)(intptr_t)"invalid include header for sertakan\n")))))))))));
}
alir_baris = 5136;
if ((alir_baris = 5136, ((((u_inc_count >= 64LL)))))) {
alir_baris = 5137;
(void)(((((u_fail(((((((int64_t)(intptr_t)"too many include headers\n")))))))))));
}
alir_baris = 5139;
(void)(({ int64_t *alir_p238 = &(((((u_inc_tok[alir_idx((int64_t)(((((u_inc_count))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))]))))); int64_t alir_v238 = (((((u_tpos))))); *alir_p238 = alir_v238; (void)0; }));
alir_baris = 5140;
(void)(((((u_inc_count)))) = ((((alir_addsub(u_inc_count, (int64_t)0, 1LL))))));
alir_baris = 5141;
(void)(((((u_expect(((((2LL))))))))));
alir_baris = 5142;
(void)(((((u_expect(((((25LL))))))))));
} else if ((alir_baris = 5143, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (44LL)))))) {
alir_baris = 5144;
(void)(((((u_skip_extern_decl())))));
} else if ((alir_baris = 5145, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (29LL)))))) {
alir_baris = 5146;
(void)(((((u_emit_function())))));
} else if ((alir_baris = 5147, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (30LL)))))) {
alir_baris = 5148;
(void)(((((u_emit_top_state())))));
} else if ((alir_baris = 5149, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (40LL)))))) {
alir_baris = 5150;
(void)(((((u_skip_struct())))));
} else if ((alir_baris = 5151, ((((u_tkind[alir_idx((int64_t)(((((u_tpos))))), (int64_t)(sizeof(u_tkind)/sizeof(u_tkind[0])))]) == (42LL)))))) {
alir_baris = 5152;
(void)(((((u_skip_struct())))));
} else {
alir_baris = 5154;
(void)(((((u_target)))) = ((((1LL)))));
alir_baris = 5155;
(void)(((((u_emit_stmt())))));
}





}
alir_baris = 5158;
return ((((0LL))));
    return 0;
}

int64_t u_copy_pre(void) {
alir_baris = 5162;
int64_t u_k = 0;
alir_baris = 5163;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 5164;
while ((alir_baris = 5164, ((((u_k < u_pre_len)))))) {
alir_baris = 5165;
(void)(((((u_oadd(((((u_pre[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_pre)/sizeof(u_pre[0])))]))))))))));
alir_baris = 5166;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 5168;
return ((((0LL))));
    return 0;
}

int64_t u_copy_mb(void) {
alir_baris = 5172;
int64_t u_k = 0;
alir_baris = 5173;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 5174;
while ((alir_baris = 5174, ((((u_k < u_mb_len)))))) {
alir_baris = 5175;
(void)(((((u_oadd(((((u_mb[alir_idx((int64_t)(((((u_k))))), (int64_t)(sizeof(u_mb)/sizeof(u_mb[0])))]))))))))));
alir_baris = 5176;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 5178;
return ((((0LL))));
    return 0;
}

int64_t u_assemble(void) {
alir_baris = 5182;
int64_t u_i = 0;
alir_baris = 5183;
int64_t u_k = 0;
alir_baris = 5184;
(void)(((((u_out_len)))) = ((((0LL)))));
alir_baris = 5185;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#include <inttypes.h>\n#include <stdint.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n")))))))))));
alir_baris = 5186;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5187;
while ((alir_baris = 5187, ((((u_i < u_inc_count)))))) {
alir_baris = 5188;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#include <")))))))))));
alir_baris = 5189;
(void)(((((u_k)))) = ((((0LL)))));
alir_baris = 5190;
while ((alir_baris = 5190, ((((u_k < u_tlen[alir_idx((int64_t)(((((u_inc_tok[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))]))))), (int64_t)(sizeof(u_tlen)/sizeof(u_tlen[0])))])))))) {
alir_baris = 5191;
(void)(((((u_oadd(((((u_txt[alir_idx((int64_t)(((((alir_addsub(u_toff[alir_idx((int64_t)(((((u_inc_tok[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_inc_tok)/sizeof(u_inc_tok[0])))]))))), (int64_t)(sizeof(u_toff)/sizeof(u_toff[0])))], (int64_t)0, u_k)))))), (int64_t)(sizeof(u_txt)/sizeof(u_txt[0])))]))))))))));
alir_baris = 5192;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
alir_baris = 5194;
(void)(((((u_oadds(((((((int64_t)(intptr_t)">\n")))))))))));
alir_baris = 5195;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5197;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"\n")))))))))));
alir_baris = 5198;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static _Thread_local int64_t alir_baris __attribute__((unused)) = 0;\nstatic inline void alir_gagal(void) {\n    if (alir_baris > 0) {\n        fprintf(stderr, \" (baris %lld)\", (long long)alir_baris);\n    }\n    fprintf(stderr, \"\\n\");\n    exit(1);\n}\n\n")))))))))));
alir_baris = 5199;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"#define ALIR_META_INIT_CAP 256u\ntypedef struct {\n    uintptr_t key;\n    int64_t size;\n    unsigned char kind;\n} alir_meta_entry;\nstatic alir_meta_entry *alir_meta_slots;\nstatic size_t alir_meta_cap;\nstatic size_t alir_meta_used;\n\nstatic inline size_t alir_meta_hash(uintptr_t key) {\n    uint64_t value = (uint64_t)key;\n    value ^= value >> 33;\n    value *= UINT64_C(0xff51afd7ed558ccd);\n    value ^= value >> 33;\n    value *= UINT64_C(0xc4ceb9fe1a85ec53);\n    value ^= value >> 33;\n    return (size_t)value;\n}\n\nstatic inline size_t alir_meta_find(alir_meta_entry *slots, size_t cap, uintptr_t key) {\n    size_t index = alir_meta_hash(key) & (cap - 1u);\n    while (slots[index].kind != 0 && slots[index].key != key) {\n        index = (index + 1u) & (cap - 1u);\n    }\n    return index;\n}\n\nstatic inline void alir_meta_grow(void) {\n    alir_meta_entry *slots;\n    size_t cap;\n    size_t i;\n    if (alir_meta_cap > SIZE_MAX / 2u) {\n        fprintf(stderr, \"alir: tabel alokasi terlalu besar\");\n        alir_gagal();\n    }\n    cap = alir_meta_cap == 0 \? ALIR_META_INIT_CAP : alir_meta_cap * 2u;\n    slots = (alir_meta_entry *)calloc(cap, sizeof(alir_meta_entry));\n    if (slots == NULL) {\n        fprintf(stderr, \"alir: tabel alokasi gagal tumbuh\");\n        alir_gagal();\n    }\n    for (i = 0; i < alir_meta_cap; i++) {\n        if (alir_meta_slots[i].kind != 0) {\n            size_t target = alir_meta_find(slots, cap, alir_meta_slots[i].key);\n            slots[target] = alir_meta_slots[i];\n        }\n    }\n    free(alir_meta_slots);\n    alir_meta_slots = slots;\n    alir_meta_cap = cap;\n}\n\nstatic inline void alir_meta_set(uintptr_t key, int64_t size, unsigned char kind) {\n    size_t index;\n    if (alir_meta_cap == 0 || alir_meta_used + 1u > (alir_meta_cap / 4u) * 3u) {\n        alir_meta_grow();\n    }\n    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n    if (alir_meta_slots[index].kind == 0) {\n        alir_meta_slots[index].key = key;\n        alir_meta_used += 1u;\n    }\n    alir_meta_slots[index].size = size;\n    alir_meta_slots[index].kind = kind;\n}\n\nstatic inline alir_meta_entry *alir_meta_lookup(uintptr_t key) {\n    size_t index;\n    if (alir_meta_cap == 0) {\n        return NULL;\n    }\n    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n    if (alir_meta_slots[index].kind == 0) {\n        return NULL;\n    }\n    return &alir_meta_slots[index];\n}\n\nstatic inline int64_t alir_idx(int64_t index, int64_t size) {\n    if (index < 0 || index >= size) {\n        fprintf(stderr, \"alir: index out of range\");\n        alir_gagal();\n    }\n    return index;\n}\n\n")))))))))));
alir_baris = 5200;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline __attribute__((always_inline)) const char *alir_teks_check_len(const char *text, const char *who, size_t *length) {\n    alir_meta_entry *entry;\n    if (text == NULL) {\n        fprintf(stderr, \"alir: %s on null text\", who);\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry != NULL) {\n        if (entry->kind == 4) {\n            fprintf(stderr, \"alir: %s on freed text\", who);\n            alir_gagal();\n        }\n        if (entry->kind != 3) {\n            fprintf(stderr, \"alir: %s on invalid text\", who);\n            alir_gagal();\n        }\n        *length = (size_t)entry->size;\n    } else {\n        *length = strlen(text);\n    }\n    return text;\n}\n\nstatic inline const char *alir_teks_check(const char *text, const char *who) {\n    alir_meta_entry *entry;\n    if (text == NULL) {\n        fprintf(stderr, \"alir: %s on null text\", who);\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry != NULL) {\n        if (entry->kind == 4) {\n            fprintf(stderr, \"alir: %s on freed text\", who);\n            alir_gagal();\n        }\n        if (entry->kind != 3) {\n            fprintf(stderr, \"alir: %s on invalid text\", who);\n            alir_gagal();\n        }\n    }\n    return text;\n}\n\nstatic inline int64_t alir_teks_panjang(const char *text) {\n    size_t length;\n    (void)alir_teks_check_len(text, \"panjang\", &length);\n    return (int64_t)length;\n}\n\n")))))))))));
alir_baris = 5201;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_byte_teks(const char *text, int64_t index) {\n    size_t length;\n    text = alir_teks_check_len(text, \"byte_teks\", &length);\n    if (index < 0 || (uint64_t)index >= (uint64_t)length) {\n        fprintf(stderr, \"alir: byte_teks out of range\");\n        alir_gagal();\n    }\n    return (int64_t)(unsigned char)text[index];\n}\n\n")))))))))));
alir_baris = 5202;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_teks_eq(const char *a, const char *b) {\n    size_t la;\n    size_t lb;\n    a = alir_teks_check_len(a, \"teks_eq\", &la);\n    b = alir_teks_check_len(b, \"teks_eq\", &lb);\n    if (la != lb) {\n        return 0;\n    }\n    return (la == 0 || memcmp(a, b, la) == 0) \? 1 : 0;\n}\n\n")))))))))));
alir_baris = 5203;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_alokasi_teks(int64_t n) {\n    char *memory;\n    if (n < 0) {\n        fprintf(stderr, \"alir: alokasi_teks ukuran negatif\");\n        alir_gagal();\n    }\n    if ((uint64_t)n > (uint64_t)SIZE_MAX - 1u) {\n        fprintf(stderr, \"alir: alokasi_teks gagal\");\n        alir_gagal();\n    }\n    memory = (char *)malloc((size_t)n + 1u);\n    if (memory == NULL) {\n        fprintf(stderr, \"alir: alokasi_teks gagal\");\n        alir_gagal();\n    }\n    memset(memory, 0, (size_t)n + 1u);\n    alir_meta_set((uintptr_t)memory, 0, 3);\n    return (int64_t)(intptr_t)memory;\n}\n\nstatic inline const char *alir_teks_salin(const char *text) {\n    size_t length;\n    char *copy;\n    text = alir_teks_check_len(text, \"teks_salin\", &length);\n    copy = (char *)malloc(length + 1u);\n    if (copy == NULL) {\n        fprintf(stderr, \"alir: teks_salin gagal\");\n        alir_gagal();\n    }\n    memcpy(copy, text, length + 1u);\n    alir_meta_set((uintptr_t)copy, (int64_t)length, 3);\n    return copy;\n}\n\nstatic inline const char *alir_teks_gabung(const char *a, const char *b) {\n    size_t la;\n    size_t lb;\n    char *joined;\n    a = alir_teks_check_len(a, \"teks_gabung\", &la);\n    b = alir_teks_check_len(b, \"teks_gabung\", &lb);\n    if (la > SIZE_MAX - lb - 1u) {\n        fprintf(stderr, \"alir: teks_gabung gagal\");\n        alir_gagal();\n    }\n    joined = (char *)malloc(la + lb + 1u);\n    if (joined == NULL) {\n        fprintf(stderr, \"alir: teks_gabung gagal\");\n        alir_gagal();\n    }\n    memcpy(joined, a, la);\n    memcpy(joined + la, b, lb + 1u);\n    alir_meta_set((uintptr_t)joined, (int64_t)(la + lb), 3);\n    return joined;\n}\n\nstatic inline int64_t alir_bebas_teks(int64_t *slot) {\n    const char *text;\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == 0) {\n        fprintf(stderr, \"alir: bebas_teks on null text\");\n        alir_gagal();\n    }\n    text = (const char *)(intptr_t)(*slot);\n    entry = alir_meta_lookup((uintptr_t)text);\n    if (entry == NULL) {\n        fprintf(stderr, \"alir: bebas_teks on non-heap text\");\n        alir_gagal();\n    }\n    if (entry->kind == 4) {\n        fprintf(stderr, \"alir: bebas_teks on freed text\");\n        alir_gagal();\n    }\n    if (entry->kind != 3) {\n        fprintf(stderr, \"alir: bebas_teks on invalid text\");\n        alir_gagal();\n    }\n    free((void *)text);\n    entry->kind = 4;\n    entry->size = 0;\n    *slot = 0;\n    return 0;\n}\n\n")))))))))));
alir_baris = 5204;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline void *alir_alok(int64_t n) {\n    void *p;\n    if (n < 0 || (uint64_t)n > (uint64_t)SIZE_MAX) {\n        fprintf(stderr, \"alir: alok ukuran tidak valid\");\n        alir_gagal();\n    }\n    p = calloc(1u, n == 0 \? 1u : (size_t)n);\n    if (p == NULL) {\n        fprintf(stderr, \"alir: alok gagal\");\n        alir_gagal();\n    }\n    alir_meta_set((uintptr_t)p, n, 1);\n    return p;\n}\n\nstatic inline int64_t alir_bebas(void **slot) {\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == NULL) {\n        fprintf(stderr, \"alir: bebas pada pointer kosong\");\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)(*slot));\n    if (entry == NULL) {\n        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\");\n        alir_gagal();\n    }\n    if (entry->kind == 2) {\n        fprintf(stderr, \"alir: bebas pada pointer yang sudah dibebaskan\");\n        alir_gagal();\n    }\n    if (entry->kind != 1) {\n        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\");\n        alir_gagal();\n    }\n    free(*slot);\n    entry->kind = 2;\n    entry->size = 0;\n    *slot = NULL;\n    return 0;\n}\n\nstatic __attribute__((noinline, unused)) int64_t alir_ptr_set(void *p, int64_t off, int64_t value) {\n    alir_meta_entry *entry;\n    if (p == NULL || off < 0 || value < 0 || value > 255) {\n        fprintf(stderr, \"alir: ptr_set di luar batas\");\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)p);\n    if (entry == NULL || entry->kind != 1) {\n        if (entry != NULL && entry->kind == 2) {\n            fprintf(stderr, \"alir: ptr_set pada pointer yang sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: ptr_set pada pointer tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    if (off >= entry->size) {\n        fprintf(stderr, \"alir: ptr_set di luar batas\");\n        alir_gagal();\n    }\n    ((unsigned char *)p)[off] = (unsigned char)value;\n    return value;\n}\n\nstatic __attribute__((noinline, unused)) int64_t alir_ptr_byte(void *p, int64_t off) {\n    alir_meta_entry *entry;\n    if (p == NULL || off < 0) {\n        fprintf(stderr, \"alir: ptr_byte di luar batas\");\n        alir_gagal();\n    }\n    entry = alir_meta_lookup((uintptr_t)p);\n    if (entry == NULL || entry->kind != 1) {\n        if (entry != NULL && entry->kind == 2) {\n            fprintf(stderr, \"alir: ptr_byte pada pointer yang sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: ptr_byte pada pointer tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    if (off >= entry->size) {\n        fprintf(stderr, \"alir: ptr_byte di luar batas\");\n        alir_gagal();\n    }\n    return (int64_t)((unsigned char *)p)[off];\n}\n\n")))))))))));
alir_baris = 5205;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"typedef struct { int64_t *data; int64_t len; int64_t cap; } alir_daftar;\nstatic inline void *alir_daftar_baru(void) {\n    alir_daftar *d = (alir_daftar *)calloc(1u, sizeof(alir_daftar));\n    if (d == NULL) { fprintf(stderr, \"alir: daftar_baru gagal\"); alir_gagal(); }\n    alir_meta_set((uintptr_t)d, 0, 5);\n    return (void *)d;\n}\nstatic inline alir_daftar *alir_daftar_check(void *h) {\n    alir_meta_entry *entry;\n    if (h == NULL) { fprintf(stderr, \"alir: daftar kosong\"); alir_gagal(); }\n    entry = alir_meta_lookup((uintptr_t)h);\n    if (entry == NULL || entry->kind != 5) {\n        if (entry != NULL && entry->kind == 6) {\n            fprintf(stderr, \"alir: daftar sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: daftar tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    return (alir_daftar *)h;\n}\nstatic inline int64_t alir_daftar_dorong(void *h, int64_t v) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (d->len == d->cap) {\n        int64_t nc = d->cap == 0 \? 4 : d->cap * 2;\n        int64_t *nd;\n        if (nc < d->cap || (uint64_t)nc > SIZE_MAX / sizeof(int64_t)) { fprintf(stderr, \"alir: daftar terlalu besar\"); alir_gagal(); }\n        nd = (int64_t *)realloc(d->data, (size_t)nc * sizeof(int64_t));\n        if (nd == NULL) { fprintf(stderr, \"alir: daftar gagal tumbuh\"); alir_gagal(); }\n        d->data = nd; d->cap = nc;\n    }\n    d->data[d->len++] = v; return v;\n}\nstatic inline int64_t alir_daftar_panjang(void *h) {\n    alir_daftar *d = alir_daftar_check(h);\n    return d->len;\n}\nstatic inline int64_t alir_daftar_ambil(void *h, int64_t i) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\"); alir_gagal(); }\n    return d->data[i];\n}\nstatic inline int64_t alir_daftar_ubah(void *h, int64_t i, int64_t v) {\n    alir_daftar *d = alir_daftar_check(h);\n    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\"); alir_gagal(); }\n    d->data[i] = v; return v;\n}\nstatic inline int64_t alir_daftar_bebas(void **slot) {\n    alir_daftar *d;\n    alir_meta_entry *entry;\n    if (slot == NULL || *slot == NULL) { fprintf(stderr, \"alir: daftar_bebas pada daftar kosong\"); alir_gagal(); }\n    entry = alir_meta_lookup((uintptr_t)(*slot));\n    if (entry == NULL || entry->kind != 5) {\n        if (entry != NULL && entry->kind == 6) {\n            fprintf(stderr, \"alir: daftar_bebas pada daftar yang sudah dibebaskan\");\n        } else {\n            fprintf(stderr, \"alir: daftar_bebas pada daftar tidak dikenal\");\n        }\n        alir_gagal();\n    }\n    d = (alir_daftar *)(*slot); free(d->data); free(d); entry->kind = 6; entry->size = 0; *slot = NULL; return 0;\n}\n\n")))))))))));
alir_baris = 5206;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline const char *alir_teks_dari_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t array_size) {\n    char *memory;\n    int64_t i;\n    if (buffer == NULL || start < 0 || length < 0 || start > array_size || length > array_size - start) {\n        fprintf(stderr, \"alir: teks_dari_arr di luar batas\");\n        alir_gagal();\n    }\n    if ((uint64_t)length > (uint64_t)SIZE_MAX - 1u) {\n        fprintf(stderr, \"alir: teks_dari_arr gagal\");\n        alir_gagal();\n    }\n    memory = (char *)malloc((size_t)length + 1u);\n    if (memory == NULL) {\n        fprintf(stderr, \"alir: teks_dari_arr gagal\");\n        alir_gagal();\n    }\n    for (i = 0; i < length; i++) {\n        int64_t value = buffer[start + i];\n        if (value < 0 || value > 255) {\n            fprintf(stderr, \"alir: teks_dari_arr bukan byte\");\n            alir_gagal();\n        }\n        memory[i] = (char)value;\n    }\n    memory[length] = '\\0';\n    alir_meta_set((uintptr_t)memory, length, 3);\n    return memory;\n}\n\n")))))))))));
alir_baris = 5207;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_tulis_byte(int64_t value) {\n    if (value < 0 || value > 255) {\n        fprintf(stderr, \"alir: tulis_byte out of range\");\n        alir_gagal();\n    }\n    return (int64_t)fputc((int)value, stdout);\n}\n\nstatic inline int64_t alir_keluar(int64_t code) {\n    if (code < 0 || code > 255) {\n        fprintf(stderr, \"alir: keluar out of range\");\n        alir_gagal();\n    }\n    exit((int)code);\n}\n\n")))))))))));
alir_baris = 5208;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_addsub(int64_t a, int64_t op, int64_t b) {\n    int64_t result;\n    if (op == 0) {\n        if (__builtin_add_overflow(a, b, &result)) {\n            fprintf(stderr, \"alir: integer overflow\");\n            alir_gagal();\n        }\n        return result;\n    }\n    if (__builtin_sub_overflow(a, b, &result)) {\n        fprintf(stderr, \"alir: integer overflow\");\n        alir_gagal();\n    }\n    return result;\n}\n\n")))))))))));
alir_baris = 5209;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_muldivmod(int64_t a, int64_t op, int64_t b) {\n    int64_t result;\n    if (op == 0) {\n        if (__builtin_mul_overflow(a, b, &result)) {\n            fprintf(stderr, \"alir: integer overflow\");\n            alir_gagal();\n        }\n        return result;\n    }\n    if (b == 0) {\n        if (op == 1) {\n            fprintf(stderr, \"alir: division by zero\");\n        } else {\n            fprintf(stderr, \"alir: modulo by zero\");\n        }\n        alir_gagal();\n    }\n    if (a == INT64_MIN && b == -1) {\n        fprintf(stderr, \"alir: integer overflow\");\n        alir_gagal();\n    }\n    if (op == 1) {\n        return a / b;\n    }\n    return a % b;\n}\n\n")))))))))));
alir_baris = 5210;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static inline int64_t alir_neg(int64_t value) {\n    if (value == INT64_MIN) {\n        fprintf(stderr, \"alir: integer overflow\");\n        alir_gagal();\n    }\n    return -value;\n}\n\n")))))))))));
alir_baris = 5211;
if ((alir_baris = 5211, ((((u_uses_arg) == (1LL)))))) {
alir_baris = 5212;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int alir_argc;\nstatic char **alir_argv;\n\n")))))))))));
alir_baris = 5213;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int64_t alir_arg(int64_t index) {\n    if (index < 0 || index >= (int64_t)alir_argc) {\n        return (int64_t)(intptr_t)\"\";\n    }\n    return (int64_t)(intptr_t)alir_argv[index];\n}\n\n")))))))))));
}
alir_baris = 5215;
if ((alir_baris = 5215, ((((u_uses_baca) == (1LL)))))) {
alir_baris = 5216;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static int64_t alir_baca_file(int64_t path, int64_t *buffer, int64_t capacity, int64_t array_size) {\n    FILE *file;\n    const char *path_text;\n    size_t path_len;\n    unsigned char chunk[4096];\n    int64_t count = 0;\n    size_t got;\n    size_t k;\n    if ((const char *)(intptr_t)path == NULL || buffer == NULL || capacity < 0 || capacity > array_size) {\n        return -1;\n    }\n    path_text = alir_teks_check_len((const char *)(intptr_t)path, \"baca_file\", &path_len);\n    if (strlen(path_text) != path_len) {\n        return -1;\n    }\n    file = fopen(path_text, \"rb\");\n    if (file == NULL) {\n        return -1;\n    }\n    while ((got = fread(chunk, 1u, sizeof(chunk), file)) > 0) {\n        if ((uint64_t)got > (uint64_t)(capacity - count)) {\n            fclose(file);\n            return -1;\n        }\n        for (k = 0; k < got; k++) {\n            buffer[count] = (int64_t)chunk[k];\n            count++;\n        }\n    }\n    if (ferror(file)) {\n        fclose(file);\n        return -1;\n    }\n    fclose(file);\n    return count;\n}\n\n")))))))))));
}
alir_baris = 5218;
if ((alir_baris = 5218, ((((u_uses_tulis) == (1LL)))))) {
alir_baris = 5219;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"static void alir_tulis_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t capacity) {\n    unsigned char chunk[4096];\n    int64_t i;\n    int64_t n;\n    int64_t k;\n    if (buffer == NULL || start < 0 || length < 0 || start > capacity || length > capacity - start) {\n        fprintf(stderr, \"alir: tulis_arr out of range\");\n        alir_gagal();\n    }\n    i = 0;\n    while (i < length) {\n        n = length - i;\n        if (n > 4096) {\n            n = 4096;\n        }\n        for (k = 0; k < n; k++) {\n            chunk[k] = (unsigned char)buffer[start + i + k];\n        }\n        (void)fwrite(chunk, 1u, (size_t)n, stdout);\n        i = i + n;\n    }\n}\n\n")))))))))));
}
alir_baris = 5221;
(void)(((((u_copy_pre())))));
alir_baris = 5222;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"int main(int argc, char **argv) {\n    (void)argc;\n    (void)argv;\n")))))))))));
alir_baris = 5223;
if ((alir_baris = 5223, ((((u_uses_arg) == (1LL)))))) {
alir_baris = 5224;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"    alir_argc = argc;\n    alir_argv = argv;\n")))))))))));
}
alir_baris = 5226;
(void)(((((u_copy_mb())))));
alir_baris = 5227;
(void)(((((u_oadds(((((((int64_t)(intptr_t)"    return 0;\n}\n")))))))))));
alir_baris = 5228;
return ((((0LL))));
    return 0;
}

int64_t u_imp_fail(int64_t u_message, int64_t u_ln) {
    (void)u_message;
    (void)u_ln;
alir_baris = 5232;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: line ")))))), "tulis_galat"), stderr))))));
alir_baris = 5233;
(void)(((((fprintf(stderr, "%lld", (long long)(((((u_ln)))))))))));
alir_baris = 5234;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)": ")))))), "tulis_galat"), stderr))))));
alir_baris = 5235;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((u_message))))), "tulis_galat"), stderr))))));
alir_baris = 5236;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"\n")))))), "tulis_galat"), stderr))))));
alir_baris = 5237;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
alir_baris = 5238;
return ((((0LL))));
    return 0;
}

int64_t u_imp_read(int64_t u_d, int64_t u_path) {
    (void)u_d;
    (void)u_path;
alir_baris = 5242;
if ((alir_baris = 5242, ((((u_d) == (0LL)))))) {
alir_baris = 5243;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s0)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s0)/sizeof(u_imp_s0[0])))))));
}
alir_baris = 5245;
if ((alir_baris = 5245, ((((u_d) == (1LL)))))) {
alir_baris = 5246;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s1)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s1)/sizeof(u_imp_s1[0])))))));
}
alir_baris = 5248;
if ((alir_baris = 5248, ((((u_d) == (2LL)))))) {
alir_baris = 5249;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s2)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s2)/sizeof(u_imp_s2[0])))))));
}
alir_baris = 5251;
if ((alir_baris = 5251, ((((u_d) == (3LL)))))) {
alir_baris = 5252;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s3)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s3)/sizeof(u_imp_s3[0])))))));
}
alir_baris = 5254;
if ((alir_baris = 5254, ((((u_d) == (4LL)))))) {
alir_baris = 5255;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s4)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s4)/sizeof(u_imp_s4[0])))))));
}
alir_baris = 5257;
if ((alir_baris = 5257, ((((u_d) == (5LL)))))) {
alir_baris = 5258;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s5)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s5)/sizeof(u_imp_s5[0])))))));
}
alir_baris = 5260;
if ((alir_baris = 5260, ((((u_d) == (6LL)))))) {
alir_baris = 5261;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s6)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s6)/sizeof(u_imp_s6[0])))))));
}
alir_baris = 5263;
if ((alir_baris = 5263, ((((u_d) == (7LL)))))) {
alir_baris = 5264;
return ((((alir_baca_file(((((u_path)))), ((((u_imp_s7)))), ((((1048576LL)))), (int64_t)(sizeof(u_imp_s7)/sizeof(u_imp_s7[0])))))));
}
alir_baris = 5266;
return ((((alir_neg(1LL)))));
    return 0;
}

int64_t u_imp_at(int64_t u_d, int64_t u_idx) {
    (void)u_d;
    (void)u_idx;
alir_baris = 5270;
if ((alir_baris = 5270, ((((u_d) == (0LL)))))) {
alir_baris = 5271;
return ((((u_imp_s0[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s0)/sizeof(u_imp_s0[0])))]))));
}
alir_baris = 5273;
if ((alir_baris = 5273, ((((u_d) == (1LL)))))) {
alir_baris = 5274;
return ((((u_imp_s1[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s1)/sizeof(u_imp_s1[0])))]))));
}
alir_baris = 5276;
if ((alir_baris = 5276, ((((u_d) == (2LL)))))) {
alir_baris = 5277;
return ((((u_imp_s2[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s2)/sizeof(u_imp_s2[0])))]))));
}
alir_baris = 5279;
if ((alir_baris = 5279, ((((u_d) == (3LL)))))) {
alir_baris = 5280;
return ((((u_imp_s3[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s3)/sizeof(u_imp_s3[0])))]))));
}
alir_baris = 5282;
if ((alir_baris = 5282, ((((u_d) == (4LL)))))) {
alir_baris = 5283;
return ((((u_imp_s4[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s4)/sizeof(u_imp_s4[0])))]))));
}
alir_baris = 5285;
if ((alir_baris = 5285, ((((u_d) == (5LL)))))) {
alir_baris = 5286;
return ((((u_imp_s5[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s5)/sizeof(u_imp_s5[0])))]))));
}
alir_baris = 5288;
if ((alir_baris = 5288, ((((u_d) == (6LL)))))) {
alir_baris = 5289;
return ((((u_imp_s6[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s6)/sizeof(u_imp_s6[0])))]))));
}
alir_baris = 5291;
return ((((u_imp_s7[alir_idx((int64_t)(((((u_idx))))), (int64_t)(sizeof(u_imp_s7)/sizeof(u_imp_s7[0])))]))));
    return 0;
}

int64_t u_imp_remember(int64_t u_path) {
    (void)u_path;
alir_baris = 5295;
int64_t u_off = 0;
alir_baris = 5296;
int64_t u_n = 0;
alir_baris = 5297;
int64_t u_i = 0;
alir_baris = 5298;
(void)(((((u_off)))) = ((((u_imp_pb_len)))));
alir_baris = 5299;
(void)(((((u_n)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
alir_baris = 5300;
if ((alir_baris = 5300, ((((alir_addsub(u_imp_pb_len, (int64_t)0, u_n) > 131072LL)))))) {
alir_baris = 5301;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: path terlalu panjang"))))), ((((0LL))))))))));
}
alir_baris = 5303;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5304;
while ((alir_baris = 5304, ((((u_i < u_n)))))) {
alir_baris = 5305;
(void)(({ int64_t *alir_p239 = &(((((u_imp_pb[alir_idx((int64_t)(((((u_imp_pb_len))))), (int64_t)(sizeof(u_imp_pb)/sizeof(u_imp_pb[0])))]))))); int64_t alir_v239 = (((((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i))))))))))); *alir_p239 = alir_v239; (void)0; }));
alir_baris = 5306;
(void)(((((u_imp_pb_len)))) = ((((alir_addsub(u_imp_pb_len, (int64_t)0, 1LL))))));
alir_baris = 5307;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5309;
return ((((u_off))));
    return 0;
}

int64_t u_imp_same(int64_t u_off, int64_t u_len, int64_t u_path) {
    (void)u_off;
    (void)u_len;
    (void)u_path;
alir_baris = 5313;
int64_t u_i = 0;
alir_baris = 5314;
int64_t u_n = 0;
alir_baris = 5315;
(void)(((((u_n)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
alir_baris = 5316;
if ((alir_baris = 5316, ((((u_n) != (u_len)))))) {
alir_baris = 5317;
return ((((0LL))));
}
alir_baris = 5319;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5320;
while ((alir_baris = 5320, ((((u_i < u_n)))))) {
alir_baris = 5321;
if ((alir_baris = 5321, ((({ int64_t alir_e240_0 = (int64_t)(intptr_t)((u_imp_pb[alir_idx((int64_t)(((((alir_addsub(u_off, (int64_t)0, u_i)))))), (int64_t)(sizeof(u_imp_pb)/sizeof(u_imp_pb[0])))])); int64_t alir_e240_1 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))); int64_t alir_e240_r = (alir_e240_0  != alir_e240_1); alir_e240_r; }))))) {
alir_baris = 5322;
return ((((0LL))));
}
alir_baris = 5324;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5326;
return ((((1LL))));
    return 0;
}

int64_t u_imp_push_ex(int64_t u_c, int64_t u_ln) {
    (void)u_c;
    (void)u_ln;
alir_baris = 5330;
if ((alir_baris = 5330, ((((u_ex_len >= 1048576LL)))))) {
alir_baris = 5331;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: hasil ekspansi terlalu besar"))))), ((((u_ln))))))))));
}
alir_baris = 5333;
(void)(({ int64_t *alir_p241 = &(((((u_ex[alir_idx((int64_t)(((((u_ex_len))))), (int64_t)(sizeof(u_ex)/sizeof(u_ex[0])))]))))); int64_t alir_v241 = (((((u_c))))); *alir_p241 = alir_v241; (void)0; }));
alir_baris = 5334;
(void)(((((u_ex_len)))) = ((((alir_addsub(u_ex_len, (int64_t)0, 1LL))))));
alir_baris = 5335;
return ((((0LL))));
    return 0;
}

int64_t u_imp_expand(int64_t u_path, int64_t u_depth, int64_t u_from_line) {
    (void)u_path;
    (void)u_depth;
    (void)u_from_line;
alir_baris = 5339;
int64_t u_n = 0;
alir_baris = 5340;
int64_t u_plen = 0;
alir_baris = 5341;
int64_t u_i = 0;
alir_baris = 5342;
int64_t u_k = 0;
alir_baris = 5343;
int64_t u_c = 0;
alir_baris = 5344;
int64_t u_rc = 0;
alir_baris = 5345;
int64_t u_line = 0;
alir_baris = 5346;
int64_t u_seen = 0;
alir_baris = 5347;
int64_t u_start = 0;
alir_baris = 5348;
int64_t u_wlen = 0;
alir_baris = 5349;
int64_t u_slash = 0;
alir_baris = 5350;
int64_t u_dlen = 0;
alir_baris = 5351;
int64_t u_rlen = 0;
alir_baris = 5352;
int64_t u_q = 0;
alir_baris = 5353;
int64_t u_is_word = 0;
alir_baris = 5354;
int64_t u_child = 0;
alir_baris = 5355;
int64_t u_dirteks = 0;
alir_baris = 5356;
int64_t u_relteks = 0;
alir_baris = 5358;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5359;
while ((alir_baris = 5359, ((((u_i < u_imp_depth)))))) {
alir_baris = 5360;
if ((alir_baris = 5360, ((({ int64_t alir_e242_0 = (int64_t)(intptr_t)((u_imp_same(((((u_imp_st_off[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))])))), ((((u_imp_st_len[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))])))), ((((u_path))))))); int64_t alir_e242_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e242_r = (alir_e242_0  == alir_e242_1); alir_e242_r; }))))) {
alir_baris = 5361;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor siklus"))))), ((((u_from_line))))))))));
}
alir_baris = 5363;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5365;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5366;
while ((alir_baris = 5366, ((((u_i < u_imp_hv_count)))))) {
alir_baris = 5367;
if ((alir_baris = 5367, ((({ int64_t alir_e243_0 = (int64_t)(intptr_t)((u_imp_same(((((u_imp_hv_off[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_hv_off)/sizeof(u_imp_hv_off[0])))])))), ((((u_imp_hv_len[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_hv_len)/sizeof(u_imp_hv_len[0])))])))), ((((u_path))))))); int64_t alir_e243_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e243_r = (alir_e243_0  == alir_e243_1); alir_e243_r; }))))) {
alir_baris = 5368;
return ((((0LL))));
}
alir_baris = 5370;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5372;
if ((alir_baris = 5372, ((((u_depth >= 8LL)))))) {
alir_baris = 5373;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor terlalu dalam"))))), ((((u_from_line))))))))));
}
alir_baris = 5375;
(void)(((((u_plen)))) = ((((alir_teks_panjang((const char *)(intptr_t)(((((u_path)))))))))));
alir_baris = 5376;
(void)(({ int64_t *alir_p244 = &(((((u_imp_st_off[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))]))))); int64_t alir_v244 = (((((u_imp_remember(((((u_path)))))))))); *alir_p244 = alir_v244; (void)0; }));
alir_baris = 5377;
(void)(({ int64_t *alir_p245 = &(((((u_imp_st_len[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))]))))); int64_t alir_v245 = (((((u_plen))))); *alir_p245 = alir_v245; (void)0; }));
alir_baris = 5378;
(void)(((((u_imp_depth)))) = ((((alir_addsub(u_imp_depth, (int64_t)0, 1LL))))));
alir_baris = 5379;
(void)(((((u_n)))) = ((((u_imp_read(((((u_depth)))), ((((u_path))))))))));
alir_baris = 5380;
if ((alir_baris = 5380, ((((u_n < 0LL)))))) {
alir_baris = 5381;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor tidak bisa membaca file"))))), ((((u_from_line))))))))));
}
alir_baris = 5384;
(void)(((((u_slash)))) = ((((alir_neg(1LL))))));
alir_baris = 5385;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5386;
while ((alir_baris = 5386, ((((u_i < u_plen)))))) {
alir_baris = 5387;
if ((alir_baris = 5387, ((({ int64_t alir_e246_0 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i)))))))); int64_t alir_e246_1 = (int64_t)(intptr_t)((47LL)); int64_t alir_e246_r = (alir_e246_0  == alir_e246_1); alir_e246_r; }))))) {
alir_baris = 5388;
(void)(((((u_slash)))) = ((((u_i)))));
}
alir_baris = 5390;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5392;
(void)(((((u_dlen)))) = ((((alir_addsub(u_slash, (int64_t)0, 1LL))))));
alir_baris = 5393;
if ((alir_baris = 5393, ((((u_dlen > 4096LL)))))) {
alir_baris = 5394;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor: path terlalu panjang"))))), ((((u_from_line))))))))));
}
alir_baris = 5396;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5397;
while ((alir_baris = 5397, ((((u_i < u_dlen)))))) {
alir_baris = 5398;
(void)(({ int64_t *alir_p247 = &(((((u_imp_tmp[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0])))]))))); int64_t alir_v247 = (((((alir_byte_teks((const char *)(intptr_t)(((((u_path))))), (int64_t)(((((u_i))))))))))); *alir_p247 = alir_v247; (void)0; }));
alir_baris = 5399;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5401;
(void)(((((u_dirteks)))) = (((((int64_t)(intptr_t)alir_teks_dari_arr(((((u_imp_tmp)))), ((((0LL)))), ((((u_dlen)))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0]))))))));
alir_baris = 5403;
(void)(((((u_line)))) = ((((1LL)))));
alir_baris = 5404;
(void)(((((u_seen)))) = ((((0LL)))));
alir_baris = 5405;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5406;
while ((alir_baris = 5406, ((((u_i < u_n)))))) {
alir_baris = 5407;
(void)(((((u_c)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5408;
if ((alir_baris = 5408, ((((u_c) == (10LL)))))) {
alir_baris = 5409;
(void)(((((u_imp_push_ex(((((10LL)))), ((((u_line))))))))));
alir_baris = 5410;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5411;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5412, ((((u_c) == (32LL))) || (((u_c) == (9LL))) || (((u_c) == (13LL)))))) {
alir_baris = 5413;
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
alir_baris = 5414;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5415, ((((u_c) == (35LL)))))) {
alir_baris = 5416;
while ((alir_baris = 5416, ((((u_i < u_n)) && ({ int64_t alir_e248_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e248_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e248_r = (alir_e248_0  != alir_e248_1); alir_e248_r; }))))) {
alir_baris = 5417;
(void)(((((({ int64_t alir_q249_0 = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))); int64_t alir_q249_1 = ((((u_line)))); u_imp_push_ex(alir_q249_0, alir_q249_1); }))))));
alir_baris = 5418;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else if ((alir_baris = 5420, ((((u_c) == (34LL)))))) {
alir_baris = 5421;
(void)(((((u_seen)))) = ((((1LL)))));
alir_baris = 5422;
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
alir_baris = 5423;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5424;
(void)(((((u_q)))) = ((((0LL)))));
alir_baris = 5425;
while ((alir_baris = 5425, ((((u_i < u_n)) && ((u_q) == (0LL)))))) {
alir_baris = 5426;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5427;
(void)(((((u_imp_push_ex(((((u_rc)))), ((((u_line))))))))));
alir_baris = 5428;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5429;
if ((alir_baris = 5429, ((((u_rc) == (92LL)) && ((u_i < u_n)))))) {
alir_baris = 5430;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5431;
if ((alir_baris = 5431, ((((u_rc) == (10LL)))))) {
alir_baris = 5432;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}
alir_baris = 5434;
(void)(((((u_imp_push_ex(((((u_rc)))), ((((u_line))))))))));
alir_baris = 5435;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5436, ((((u_rc) == (34LL)))))) {
alir_baris = 5437;
(void)(((((u_q)))) = ((((1LL)))));
} else if ((alir_baris = 5438, ((((u_rc) == (10LL)))))) {
alir_baris = 5439;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
}


}
} else if ((alir_baris = 5442, ((((u_is_letter(((((u_c)))))))) || (((u_is_digit(((((u_c))))))))))) {
alir_baris = 5443;
(void)(((((u_start)))) = ((((u_i)))));
alir_baris = 5444;
while ((alir_baris = 5444, ((((u_i < u_n)) && (((((((u_is_letter(((((u_imp_at(((((u_depth)))), ((((u_i))))))))))))) || (((u_is_digit(((((u_imp_at(((((u_depth)))), ((((u_i))))))))))))))))))))) {
alir_baris = 5445;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5447;
(void)(((((u_wlen)))) = ((((alir_addsub(u_i, (int64_t)1, u_start))))));
alir_baris = 5448;
(void)(((((u_is_word)))) = ((((0LL)))));
alir_baris = 5449;
if ((alir_baris = 5449, ((((u_wlen) == (5LL)) && ({ int64_t alir_e250_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_start))))))); int64_t alir_e250_1 = (int64_t)(intptr_t)((105LL)); int64_t alir_e250_r = (alir_e250_0  == alir_e250_1); alir_e250_r; }) && ({ int64_t alir_e251_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 1LL)))))))); int64_t alir_e251_1 = (int64_t)(intptr_t)((109LL)); int64_t alir_e251_r = (alir_e251_0  == alir_e251_1); alir_e251_r; }) && ({ int64_t alir_e252_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 2LL)))))))); int64_t alir_e252_1 = (int64_t)(intptr_t)((112LL)); int64_t alir_e252_r = (alir_e252_0  == alir_e252_1); alir_e252_r; }) && ({ int64_t alir_e253_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 3LL)))))))); int64_t alir_e253_1 = (int64_t)(intptr_t)((111LL)); int64_t alir_e253_r = (alir_e253_0  == alir_e253_1); alir_e253_r; }) && ({ int64_t alir_e254_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((alir_addsub(u_start, (int64_t)0, 4LL)))))))); int64_t alir_e254_1 = (int64_t)(intptr_t)((114LL)); int64_t alir_e254_r = (alir_e254_0  == alir_e254_1); alir_e254_r; }))))) {
alir_baris = 5450;
(void)(((((u_is_word)))) = ((((1LL)))));
}
alir_baris = 5452;
if ((alir_baris = 5452, ((((u_is_word) == (1LL)))))) {
alir_baris = 5453;
if ((alir_baris = 5453, ((((u_seen) == (1LL)))))) {
alir_baris = 5454;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor harus sebelum deklarasi"))))), ((((u_line))))))))));
}
alir_baris = 5456;
(void)(((((u_q)))) = ((((0LL)))));
alir_baris = 5457;
while ((alir_baris = 5457, ((((u_q) == (0LL)))))) {
alir_baris = 5458;
if ((alir_baris = 5458, ((((u_i < u_n)) && (((((({ int64_t alir_e255_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e255_1 = (int64_t)(intptr_t)((32LL)); int64_t alir_e255_r = (alir_e255_0  == alir_e255_1); alir_e255_r; })) || (({ int64_t alir_e256_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e256_1 = (int64_t)(intptr_t)((9LL)); int64_t alir_e256_r = (alir_e256_0  == alir_e256_1); alir_e256_r; })) || (({ int64_t alir_e257_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e257_1 = (int64_t)(intptr_t)((13LL)); int64_t alir_e257_r = (alir_e257_0  == alir_e257_1); alir_e257_r; })))))))))) {
alir_baris = 5459;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5460, ((((u_i < u_n)) && ({ int64_t alir_e258_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e258_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e258_r = (alir_e258_0  == alir_e258_1); alir_e258_r; }))))) {
alir_baris = 5461;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5462;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5463, ((((u_i < u_n)) && ({ int64_t alir_e259_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e259_1 = (int64_t)(intptr_t)((35LL)); int64_t alir_e259_r = (alir_e259_0  == alir_e259_1); alir_e259_r; }))))) {
alir_baris = 5464;
while ((alir_baris = 5464, ((((u_i < u_n)) && ({ int64_t alir_e260_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e260_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e260_r = (alir_e260_0  != alir_e260_1); alir_e260_r; }))))) {
alir_baris = 5465;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else {
alir_baris = 5468;
(void)(((((u_q)))) = ((((1LL)))));
}


}
alir_baris = 5471;
if ((alir_baris = 5471, ((((u_i >= u_n))) || (({ int64_t alir_e261_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e261_1 = (int64_t)(intptr_t)((34LL)); int64_t alir_e261_r = (alir_e261_0  != alir_e261_1); alir_e261_r; }))))) {
alir_baris = 5472;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor butuh path string"))))), ((((u_line))))))))));
}
alir_baris = 5474;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5475;
(void)(((((u_rlen)))) = ((((0LL)))));
alir_baris = 5476;
while ((alir_baris = 5476, ((((u_i < u_n)) && ({ int64_t alir_e262_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e262_1 = (int64_t)(intptr_t)((34LL)); int64_t alir_e262_r = (alir_e262_0  != alir_e262_1); alir_e262_r; }))))) {
alir_baris = 5477;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
alir_baris = 5478;
if ((alir_baris = 5478, ((((u_rc) == (10LL)))))) {
alir_baris = 5479;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor tidak ditutup"))))), ((((u_line))))))))));
}
alir_baris = 5481;
if ((alir_baris = 5481, ((((u_rc) == (92LL)) && ((alir_addsub(u_i, (int64_t)0, 1LL) < u_n)))))) {
alir_baris = 5482;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5483;
(void)(((((u_rc)))) = ((((u_imp_at(((((u_depth)))), ((((u_i))))))))));
}
alir_baris = 5485;
if ((alir_baris = 5485, ((((u_rlen >= 4096LL)))))) {
alir_baris = 5486;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor terlalu panjang"))))), ((((u_line))))))))));
}
alir_baris = 5488;
(void)(({ int64_t *alir_p263 = &(((((u_imp_tmp[alir_idx((int64_t)(((((u_rlen))))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0])))]))))); int64_t alir_v263 = (((((u_rc))))); *alir_p263 = alir_v263; (void)0; }));
alir_baris = 5489;
(void)(((((u_rlen)))) = ((((alir_addsub(u_rlen, (int64_t)0, 1LL))))));
alir_baris = 5490;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5492;
if ((alir_baris = 5492, ((((u_i >= u_n)))))) {
alir_baris = 5493;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor tidak ditutup"))))), ((((u_line))))))))));
}
alir_baris = 5495;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5496;
if ((alir_baris = 5496, ((((u_rlen) == (0LL)))))) {
alir_baris = 5497;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"path impor kosong"))))), ((((u_line))))))))));
}
alir_baris = 5499;
(void)(((((u_q)))) = ((((0LL)))));
alir_baris = 5500;
while ((alir_baris = 5500, ((((u_q) == (0LL)))))) {
alir_baris = 5501;
if ((alir_baris = 5501, ((((u_i < u_n)) && (((((({ int64_t alir_e264_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e264_1 = (int64_t)(intptr_t)((32LL)); int64_t alir_e264_r = (alir_e264_0  == alir_e264_1); alir_e264_r; })) || (({ int64_t alir_e265_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e265_1 = (int64_t)(intptr_t)((9LL)); int64_t alir_e265_r = (alir_e265_0  == alir_e265_1); alir_e265_r; })) || (({ int64_t alir_e266_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e266_1 = (int64_t)(intptr_t)((13LL)); int64_t alir_e266_r = (alir_e266_0  == alir_e266_1); alir_e266_r; })))))))))) {
alir_baris = 5502;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5503, ((((u_i < u_n)) && ({ int64_t alir_e267_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e267_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e267_r = (alir_e267_0  == alir_e267_1); alir_e267_r; }))))) {
alir_baris = 5504;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5505;
(void)(((((u_line)))) = ((((alir_addsub(u_line, (int64_t)0, 1LL))))));
} else if ((alir_baris = 5506, ((((u_i < u_n)) && ({ int64_t alir_e268_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e268_1 = (int64_t)(intptr_t)((35LL)); int64_t alir_e268_r = (alir_e268_0  == alir_e268_1); alir_e268_r; }))))) {
alir_baris = 5507;
while ((alir_baris = 5507, ((((u_i < u_n)) && ({ int64_t alir_e269_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e269_1 = (int64_t)(intptr_t)((10LL)); int64_t alir_e269_r = (alir_e269_0  != alir_e269_1); alir_e269_r; }))))) {
alir_baris = 5508;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
} else {
alir_baris = 5511;
(void)(((((u_q)))) = ((((1LL)))));
}


}
alir_baris = 5514;
if ((alir_baris = 5514, ((((u_i >= u_n))) || (({ int64_t alir_e270_0 = (int64_t)(intptr_t)((u_imp_at(((((u_depth)))), ((((u_i))))))); int64_t alir_e270_1 = (int64_t)(intptr_t)((59LL)); int64_t alir_e270_r = (alir_e270_0  != alir_e270_1); alir_e270_r; }))))) {
alir_baris = 5515;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor butuh ';'"))))), ((((u_line))))))))));
}
alir_baris = 5517;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
alir_baris = 5518;
(void)(((((u_relteks)))) = (((((int64_t)(intptr_t)alir_teks_dari_arr(((((u_imp_tmp)))), ((((0LL)))), ((((u_rlen)))), (int64_t)(sizeof(u_imp_tmp)/sizeof(u_imp_tmp[0]))))))));
alir_baris = 5519;
if ((alir_baris = 5519, ((({ int64_t alir_e271_0 = (int64_t)(intptr_t)((alir_byte_teks((const char *)(intptr_t)(((((u_relteks))))), (int64_t)(((((0LL)))))))); int64_t alir_e271_1 = (int64_t)(intptr_t)((47LL)); int64_t alir_e271_r = (alir_e271_0  == alir_e271_1); alir_e271_r; }))))) {
alir_baris = 5520;
(void)(((((u_child)))) = ((((u_relteks)))));
alir_baris = 5521;
(void)(((((u_imp_expand(((((u_child)))), ((((alir_addsub(u_depth, (int64_t)0, 1LL))))), ((((u_line))))))))));
alir_baris = 5522;
(void)(((((alir_bebas_teks(&(((((u_child)))))))))));
} else {
alir_baris = 5524;
(void)(((((u_child)))) = (((((int64_t)(intptr_t)alir_teks_gabung((const char *)(intptr_t)(((((u_dirteks))))), (const char *)(intptr_t)(((((u_relteks)))))))))));
alir_baris = 5525;
(void)(((((alir_bebas_teks(&(((((u_relteks)))))))))));
alir_baris = 5526;
(void)(((((u_imp_expand(((((u_child)))), ((((alir_addsub(u_depth, (int64_t)0, 1LL))))), ((((u_line))))))))));
alir_baris = 5527;
(void)(((((alir_bebas_teks(&(((((u_child)))))))))));
}
} else {
alir_baris = 5530;
(void)(((((u_seen)))) = ((((1LL)))));
alir_baris = 5531;
(void)(((((u_k)))) = ((((u_start)))));
alir_baris = 5532;
while ((alir_baris = 5532, ((((u_k < u_i)))))) {
alir_baris = 5533;
(void)(((((({ int64_t alir_q272_0 = ((((u_imp_at(((((u_depth)))), ((((u_k))))))))); int64_t alir_q272_1 = ((((u_line)))); u_imp_push_ex(alir_q272_0, alir_q272_1); }))))));
alir_baris = 5534;
(void)(((((u_k)))) = ((((alir_addsub(u_k, (int64_t)0, 1LL))))));
}
}
} else {
alir_baris = 5538;
(void)(((((u_seen)))) = ((((1LL)))));
alir_baris = 5539;
(void)(((((u_imp_push_ex(((((u_c)))), ((((u_line))))))))));
alir_baris = 5540;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}




}
alir_baris = 5543;
(void)(((((alir_bebas_teks(&(((((u_dirteks)))))))))));
alir_baris = 5544;
(void)(((((u_imp_depth)))) = ((((alir_addsub(u_imp_depth, (int64_t)1, 1LL))))));
alir_baris = 5545;
if ((alir_baris = 5545, ((((u_imp_hv_count >= 256LL)))))) {
alir_baris = 5546;
(void)(((((u_imp_fail(((((((int64_t)(intptr_t)"impor terlalu banyak"))))), ((((u_from_line))))))))));
}
alir_baris = 5548;
(void)(({ int64_t *alir_p273 = &(((((u_imp_hv_off[alir_idx((int64_t)(((((u_imp_hv_count))))), (int64_t)(sizeof(u_imp_hv_off)/sizeof(u_imp_hv_off[0])))]))))); int64_t alir_v273 = (((((u_imp_st_off[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_off)/sizeof(u_imp_st_off[0])))]))))); *alir_p273 = alir_v273; (void)0; }));
alir_baris = 5549;
(void)(({ int64_t *alir_p274 = &(((((u_imp_hv_len[alir_idx((int64_t)(((((u_imp_hv_count))))), (int64_t)(sizeof(u_imp_hv_len)/sizeof(u_imp_hv_len[0])))]))))); int64_t alir_v274 = (((((u_imp_st_len[alir_idx((int64_t)(((((u_depth))))), (int64_t)(sizeof(u_imp_st_len)/sizeof(u_imp_st_len[0])))]))))); *alir_p274 = alir_v274; (void)0; }));
alir_baris = 5550;
(void)(((((u_imp_hv_count)))) = ((((alir_addsub(u_imp_hv_count, (int64_t)0, 1LL))))));
alir_baris = 5551;
return ((((0LL))));
    return 0;
}

int64_t u_imp_run(void) {
alir_baris = 5555;
int64_t u_i = 0;
alir_baris = 5556;
(void)(((((u_imp_depth)))) = ((((0LL)))));
alir_baris = 5557;
(void)(((((u_imp_pb_len)))) = ((((0LL)))));
alir_baris = 5558;
(void)(((((u_imp_hv_count)))) = ((((0LL)))));
alir_baris = 5559;
(void)(((((u_ex_len)))) = ((((0LL)))));
alir_baris = 5560;
if ((alir_baris = 5560, ((((u_fast_mode) == (1LL)))))) {
alir_baris = 5561;
(void)(((((({ int64_t alir_q275_0 = ((((alir_arg((int64_t)(((((2LL)))))))))); int64_t alir_q275_1 = ((((0LL)))); int64_t alir_q275_2 = ((((0LL)))); u_imp_expand(alir_q275_0, alir_q275_1, alir_q275_2); }))))));
} else {
alir_baris = 5563;
(void)(((((({ int64_t alir_q276_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q276_1 = ((((0LL)))); int64_t alir_q276_2 = ((((0LL)))); u_imp_expand(alir_q276_0, alir_q276_1, alir_q276_2); }))))));
}
alir_baris = 5565;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5566;
while ((alir_baris = 5566, ((((u_i < u_ex_len)))))) {
alir_baris = 5567;
(void)(({ int64_t *alir_p277 = &(((((u_src[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]))))); int64_t alir_v277 = (((((u_ex[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_ex)/sizeof(u_ex[0])))]))))); *alir_p277 = alir_v277; (void)0; }));
alir_baris = 5568;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5570;
(void)(((((u_src_len)))) = ((((u_ex_len)))));
alir_baris = 5571;
return ((((0LL))));
    return 0;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    alir_argc = argc;
    alir_argv = argv;
alir_baris = 5574;
(void)(((((u_fast_mode)))) = ((((0LL)))));
alir_baris = 5575;
if ((alir_baris = 5575, ((((({ int64_t alir_q278_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q278_1 = ((((((int64_t)(intptr_t)"--fast"))))); alir_teks_eq((const char *)(intptr_t)(alir_q278_0), (const char *)(intptr_t)(alir_q278_1)); }))))))) {
alir_baris = 5576;
(void)(((((u_fast_mode)))) = ((((1LL)))));
alir_baris = 5577;
(void)(((((u_src_len)))) = ((((({ int64_t alir_q279_0 = ((((alir_arg((int64_t)(((((2LL)))))))))); int64_t alir_q279_2 = ((((1048576LL)))); alir_baca_file(alir_q279_0, ((((u_src)))), alir_q279_2, (int64_t)(sizeof(u_src)/sizeof(u_src[0]))); }))))));
} else {
alir_baris = 5579;
(void)(((((u_src_len)))) = ((((({ int64_t alir_q280_0 = ((((alir_arg((int64_t)(((((1LL)))))))))); int64_t alir_q280_2 = ((((1048576LL)))); alir_baca_file(alir_q280_0, ((((u_src)))), alir_q280_2, (int64_t)(sizeof(u_src)/sizeof(u_src[0]))); }))))));
}
alir_baris = 5581;
if ((alir_baris = 5581, ((((u_src_len < 0LL)))))) {
alir_baris = 5582;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: cannot read input (missing file or larger than 1048576 bytes)\n")))))), "tulis_galat"), stderr))))));
alir_baris = 5583;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 5585;
(void)(((((u_i)))) = ((((0LL)))));
alir_baris = 5586;
while ((alir_baris = 5586, ((((u_i < u_src_len)))))) {
alir_baris = 5587;
if ((alir_baris = 5587, ((((u_src[alir_idx((int64_t)(((((u_i))))), (int64_t)(sizeof(u_src)/sizeof(u_src[0])))]) == (0LL)))))) {
alir_baris = 5588;
(void)(((((fputs(alir_teks_check((const char *)(intptr_t)(((((((int64_t)(intptr_t)"compiler: NUL byte in input\n")))))), "tulis_galat"), stderr))))));
alir_baris = 5589;
(void)(((((alir_keluar((int64_t)(((((1LL)))))))))));
}
alir_baris = 5591;
(void)(((((u_i)))) = ((((alir_addsub(u_i, (int64_t)0, 1LL))))));
}
alir_baris = 5593;
if ((alir_baris = 5593, ((({ int64_t alir_e281_0 = (int64_t)(intptr_t)((u_is_pipeline())); int64_t alir_e281_1 = (int64_t)(intptr_t)((1LL)); int64_t alir_e281_r = (alir_e281_0  == alir_e281_1); alir_e281_r; }))))) {
alir_baris = 5594;
(void)(((((u_compile_pipeline())))));
alir_baris = 5595;
(void)(((((alir_tulis_arr(((((u_out)))), ((((0LL)))), ((((u_out_len)))), (int64_t)(sizeof(u_out)/sizeof(u_out[0]))))))));
alir_baris = 5596;
(void)(((((alir_keluar((int64_t)(((((0LL)))))))))));
}
alir_baris = 5598;
(void)(((((u_imp_run())))));
alir_baris = 5599;
(void)(((((u_uses_arg)))) = ((((0LL)))));
alir_baris = 5600;
(void)(((((u_uses_baca)))) = ((((0LL)))));
alir_baris = 5601;
(void)(((((u_uses_tulis)))) = ((((0LL)))));
alir_baris = 5602;
(void)(((((u_sig_extern)))) = ((((0LL)))));
alir_baris = 5603;
(void)(((((u_inc_count)))) = ((((0LL)))));
alir_baris = 5604;
(void)(((((u_sym_count)))) = ((((0LL)))));
alir_baris = 5605;
(void)(((((u_scope_depth)))) = ((((0LL)))));
alir_baris = 5606;
(void)(((((u_expr_depth)))) = ((((0LL)))));
alir_baris = 5607;
(void)(((((u_seq_id)))) = ((((0LL)))));
alir_baris = 5608;
(void)(((((u_fn_count)))) = ((((0LL)))));
alir_baris = 5609;
(void)(((((u_cur_ret)))) = ((((1LL)))));
alir_baris = 5610;
(void)(((((u_lex_all())))));
alir_baris = 5611;
(void)(((((u_scan_enums())))));
alir_baris = 5612;
(void)(((((u_scan_structs())))));
alir_baris = 5613;
(void)(((((u_scan_prototypes())))));
alir_baris = 5614;
(void)(((((u_prescan_globals())))));
alir_baris = 5615;
(void)(((((u_emit_program())))));
alir_baris = 5616;
(void)(((((u_assemble())))));
alir_baris = 5617;
(void)(((((alir_tulis_arr(((((u_out)))), ((((0LL)))), ((((u_out_len)))), (int64_t)(sizeof(u_out)/sizeof(u_out[0]))))))));
alir_baris = 5618;
(void)(((((alir_keluar((int64_t)(((((0LL)))))))))));
    return 0;
}
