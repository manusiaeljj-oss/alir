/* Implementasi acuan C untuk ukur (pembanding fixture; bukan bagian rilis Alir).
 * Tahap 1: masukan baris teks; tahap 2: masukan JSON, bangun-stl biner. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#define PI 3.14159265358979323846

typedef struct { int kind; double a, b, c; } Benda;
typedef struct { double *v; int nv, cv; int *f; int nf, cf; } Mesh;

static Benda *benda = NULL;
static int nbenda = 0, cbenda = 0;
static char stl_path[4096] = "";
static double g_tot_v = 0.0, g_tot_m = 0.0;

static int next_tok(char **p, char *out, size_t cap) {
    char *s = *p;
    size_t n = 0;
    while (*s == ' ' || *s == '\t' || *s == '\r') s++;
    while (*s && *s != ' ' && *s != '\t' && *s != '\r' && *s != '\n') {
        if (n + 1 < cap) out[n++] = *s;
        s++;
    }
    out[n] = '\0';
    *p = s;
    return n > 0;
}
static int parse_num(const char *t, double *v) {
    char *end = NULL;
    if (t[0] == '\0') return 0;
    errno = 0;
    *v = strtod(t, &end);
    if (end == t || *end != '\0' || !isfinite(*v)) return 0;
    return 1;
}
static int ok_num(double v) { return v > 0.0 && v <= 1.0e50; }
static int err_out(const char *kode, const char *pesan, int baris, const char *saran) {
    printf("{\"ok\":false,\"galat\":{\"kode\":\"%s\",\"pesan\":\"%s\",\"baris\":%d,\"saran\":\"%s\"}}\n",
           kode, pesan, baris, saran);
    return 1;
}

static void add_benda(int kind, double a, double b, double c) {
    if (nbenda >= cbenda) {
        cbenda = cbenda ? cbenda * 2 : 64;
        benda = (Benda *)realloc(benda, (size_t)cbenda * sizeof(Benda));
        if (benda == NULL) exit(2);
    }
    benda[nbenda].kind = kind;
    benda[nbenda].a = a; benda[nbenda].b = b; benda[nbenda].c = c;
    nbenda++;
}

/* --- Mesh dan STL --- */
static void mv_add(Mesh *m, double x, double y, double z) {
    if (m->nv + 3 > m->cv) {
        m->cv = m->cv ? m->cv * 2 : 1024;
        m->v = (double *)realloc(m->v, (size_t)m->cv * sizeof(double));
        if (m->v == NULL) exit(2);
    }
    m->v[m->nv++] = x; m->v[m->nv++] = y; m->v[m->nv++] = z;
}
static int mv_new(Mesh *m, double x, double y, double z) {
    int idx = m->nv / 3;
    mv_add(m, x, y, z);
    return idx;
}
static void mf_add(Mesh *m, int a, int b, int c) {
    if (m->nf + 3 > m->cf) {
        m->cf = m->cf ? m->cf * 2 : 1024;
        m->f = (int *)realloc(m->f, (size_t)m->cf * sizeof(int));
        if (m->f == NULL) exit(2);
    }
    m->f[m->nf++] = a; m->f[m->nf++] = b; m->f[m->nf++] = c;
}
static void mesh_kotak(Mesh *m, double a, double b, double c) {
    double hx = a * 0.5, hy = b * 0.5, hz = c * 0.5;
    int v0 = mv_new(m, -hx, -hy, -hz);
    int v1 = mv_new(m, hx, -hy, -hz);
    int v2 = mv_new(m, hx, hy, -hz);
    int v3 = mv_new(m, -hx, hy, -hz);
    int v4 = mv_new(m, -hx, -hy, hz);
    int v5 = mv_new(m, hx, -hy, hz);
    int v6 = mv_new(m, hx, hy, hz);
    int v7 = mv_new(m, -hx, hy, hz);
    mf_add(m, v0, v2, v1); mf_add(m, v0, v3, v2);
    mf_add(m, v4, v5, v6); mf_add(m, v4, v6, v7);
    mf_add(m, v0, v1, v5); mf_add(m, v0, v5, v4);
    mf_add(m, v3, v7, v6); mf_add(m, v3, v6, v2);
    mf_add(m, v0, v4, v7); mf_add(m, v0, v7, v3);
    mf_add(m, v1, v2, v6); mf_add(m, v1, v6, v5);
}
static void mesh_bola(Mesh *m, double r) {
    int S = 32, R = 16;
    int top = mv_new(m, 0.0, 0.0, r);
    int bot = mv_new(m, 0.0, 0.0, -r);
    int rb = bot + 1;
    int ring, seg;
    for (ring = 1; ring < R; ring++) {
        double theta = PI * (double)ring / (double)R;
        double rad = r * sin(theta);
        double z = r * cos(theta);
        for (seg = 0; seg < S; seg++) {
            double phi = 2.0 * PI * (double)seg / (double)S;
            mv_add(m, rad * cos(phi), rad * sin(phi), z);
        }
    }
    for (seg = 0; seg < S; seg++) {
        int sn = (seg + 1) % S;
        int btop = rb + (R - 2) * S;
        mf_add(m, top, rb + seg, rb + sn);
        mf_add(m, bot, btop + sn, btop + seg);
    }
    for (ring = 1; ring < R - 1; ring++) {
        int base = rb + (ring - 1) * S;
        for (seg = 0; seg < S; seg++) {
            int sn = (seg + 1) % S;
            mf_add(m, base + seg, base + S + seg, base + S + sn);
            mf_add(m, base + seg, base + S + sn, base + sn);
        }
    }
}
static void mesh_silinder(Mesh *m, double r, double t) {
    int S = 32, seg;
    double hz = t * 0.5;
    int cb = mv_new(m, 0.0, 0.0, -hz);
    int ct = mv_new(m, 0.0, 0.0, hz);
    int tbase = ct + 1;
    int bbase = ct + 1 + S;
    for (seg = 0; seg < S; seg++) {
        double phi = 2.0 * PI * (double)seg / (double)S;
        mv_add(m, r * cos(phi), r * sin(phi), hz);
    }
    for (seg = 0; seg < S; seg++) {
        double phi = 2.0 * PI * (double)seg / (double)S;
        mv_add(m, r * cos(phi), r * sin(phi), -hz);
    }
    for (seg = 0; seg < S; seg++) {
        int sn = (seg + 1) % S;
        int ts = tbase + seg, tn = tbase + sn;
        int bs = bbase + seg, bn = bbase + sn;
        mf_add(m, ct, ts, tn);
        mf_add(m, cb, bn, bs);
        mf_add(m, ts, bs, bn);
        mf_add(m, ts, bn, tn);
    }
}
static double mesh_volume(const Mesh *m) {
    int nt = m->nf / 3, i;
    double v = 0.0;
    for (i = 0; i < nt; i++) {
        int ia = m->f[i * 3] * 3, ib = m->f[i * 3 + 1] * 3, ic = m->f[i * 3 + 2] * 3;
        double x0 = m->v[ia], y0 = m->v[ia + 1], z0 = m->v[ia + 2];
        double x1 = m->v[ib], y1 = m->v[ib + 1], z1 = m->v[ib + 2];
        double x2 = m->v[ic], y2 = m->v[ic + 1], z2 = m->v[ic + 2];
        v += (x0 * (y1 * z2 - z1 * y2) + y0 * (z1 * x2 - x1 * z2) + z0 * (x1 * y2 - y1 * x2)) / 6.0;
    }
    return v;
}
static int mesh_closed(const Mesh *m, int vcnt) {
    int nt = m->nf / 3, cap = 8, i, used = 0;
    int *keys, *cnts, *sgn;
    if (nt <= 0 || vcnt <= 0) return 0;
    while (cap < nt * 6) cap *= 2;
    keys = (int *)malloc((size_t)cap * sizeof(int));
    cnts = (int *)calloc((size_t)cap, sizeof(int));
    sgn = (int *)calloc((size_t)cap, sizeof(int));
    if (keys == NULL || cnts == NULL || sgn == NULL) exit(2);
    for (i = 0; i < cap; i++) keys[i] = -1;
    for (i = 0; i < nt * 3; i++) {
        int u = m->f[i], v = m->f[(i / 3) * 3 + ((i % 3) + 1) % 3];
        int lo = u < v ? u : v, hi = u < v ? v : u;
        int k, idx;
        if (u == v) { free(keys); free(cnts); free(sgn); return 0; }
        k = lo * vcnt + hi;
        idx = k % cap;
        while (keys[idx] != -1 && keys[idx] != k) { idx++; if (idx >= cap) idx = 0; }
        if (keys[idx] == -1) { keys[idx] = k; cnts[idx] = 0; sgn[idx] = 0; }
        cnts[idx]++;
        sgn[idx] += (u < v) ? 1 : -1;
    }
    for (i = 0; i < cap; i++) {
        if (keys[i] != -1) {
            used++;
            if (cnts[i] != 2 || sgn[i] != 0) { free(keys); free(cnts); free(sgn); return 0; }
        }
    }
    free(keys); free(cnts); free(sgn);
    return used > 0 ? 1 : 0;
}
static void put_u32(FILE *f, uint32_t v) {
    unsigned char b[4];
    b[0] = (unsigned char)(v & 255u); b[1] = (unsigned char)((v >> 8) & 255u);
    b[2] = (unsigned char)((v >> 16) & 255u); b[3] = (unsigned char)((v >> 24) & 255u);
    fwrite(b, 1u, 4u, f);
}
static void put_f32(FILE *f, double d) {
    float v = (float)d;
    uint32_t u;
    memcpy(&u, &v, sizeof(u));
    put_u32(f, u);
}
static int write_stl(const char *path, const Mesh *m) {
    FILE *f;
    int nt = m->nf / 3, i, k;
    char head[80];
    if (path == NULL || path[0] == '\0') return -1;
    f = fopen(path, "wb");
    if (f == NULL) return -1;
    memset(head, 32, sizeof(head));
    memcpy(head, "Alir ukur bangun-stl v3.7.1", 27);
    fwrite(head, 1u, 80u, f);
    put_u32(f, (uint32_t)nt);
    for (i = 0; i < nt; i++) {
        int ia = m->f[i * 3] * 3, ib = m->f[i * 3 + 1] * 3, ic = m->f[i * 3 + 2] * 3;
        double x0 = m->v[ia], y0 = m->v[ia + 1], z0 = m->v[ia + 2];
        double x1 = m->v[ib], y1 = m->v[ib + 1], z1 = m->v[ib + 2];
        double x2 = m->v[ic], y2 = m->v[ic + 1], z2 = m->v[ic + 2];
        double ex1 = x1 - x0, ey1 = y1 - y0, ez1 = z1 - z0;
        double ex2 = x2 - x0, ey2 = y2 - y0, ez2 = z2 - z0;
        double nx = ey1 * ez2 - ez1 * ey2;
        double ny = ez1 * ex2 - ex1 * ez2;
        double nz = ex1 * ey2 - ey1 * ex2;
        double nl = sqrt(nx * nx + ny * ny + nz * nz);
        if (nl > 0.0) { nx /= nl; ny /= nl; nz /= nl; }
        else { nx = 0.0; ny = 0.0; nz = 0.0; }
        put_f32(f, nx); put_f32(f, ny); put_f32(f, nz);
        put_f32(f, x0); put_f32(f, y0); put_f32(f, z0);
        put_f32(f, x1); put_f32(f, y1); put_f32(f, z1);
        put_f32(f, x2); put_f32(f, y2); put_f32(f, z2);
        { unsigned char z[2] = {0, 0}; fwrite(z, 1u, 2u, f); }
        (void)k;
    }
    if (fclose(f) != 0) return -1;
    return m->nv; /* nonneg */
}

/* --- Parser JSON minimal untuk skema ukur --- */
typedef struct { const char *p; int bad; } JP;
static void jskip(JP *j) { while (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r') j->p++; }
static int jstr(JP *j, char *out, size_t cap) {
    size_t n = 0;
    if (*j->p != '"') { j->bad = 1; return 0; }
    j->p++;
    while (*j->p && *j->p != '"') {
        unsigned char c = (unsigned char)*j->p++;
        if (c == '\\') {
            char e = *j->p++;
            if (e == '\0') { j->bad = 1; return 0; }
            if (e == '"') c = '"';
            else if (e == '\\') c = '\\';
            else if (e == '/') c = '/';
            else if (e == 'b') c = '\b';
            else if (e == 'f') c = '\f';
            else if (e == 'n') c = '\n';
            else if (e == 'r') c = '\r';
            else if (e == 't') c = '\t';
            else if (e == 'u') {
                int k, cp = 0;
                for (k = 0; k < 4; k++) {
                    char h = j->p[k];
                    int d = (h >= '0' && h <= '9') ? h - '0' :
                            (h >= 'a' && h <= 'f') ? h - 'a' + 10 :
                            (h >= 'A' && h <= 'F') ? h - 'A' + 10 : -1;
                    if (d < 0) { j->bad = 1; return 0; }
                    cp = cp * 16 + d;
                }
                j->p += 4;
                c = (unsigned char)(cp < 256 ? cp : '?');
            } else { j->bad = 1; return 0; }
        } else if (c < 32) { j->bad = 1; return 0; }
        if (n + 1 < cap) out[n++] = (char)c;
    }
    if (*j->p != '"') { j->bad = 1; return 0; }
    j->p++;
    out[n] = '\0';
    return 1;
}
static int jnum(JP *j, double *v) {
    char tok[128];
    size_t n = 0;
    const char *s = j->p;
    while (*s && n + 1 < sizeof(tok) &&
           ((*s >= '0' && *s <= '9') || *s == '-' || *s == '+' || *s == '.' || *s == 'e' || *s == 'E')) {
        tok[n++] = *s++;
    }
    tok[n] = '\0';
    if (n == 0 || !parse_num(tok, v)) { j->bad = 1; return 0; }
    j->p = s;
    return 1;
}
static int jskip_value(JP *j) {
    char tmp[256]; double v;
    jskip(j);
    if (*j->p == '"') return jstr(j, tmp, sizeof(tmp));
    if (*j->p == '{') {
        j->p++; jskip(j);
        if (*j->p == '}') { j->p++; return 1; }
        for (;;) {
            if (!jstr(j, tmp, sizeof(tmp))) return 0;
            jskip(j); if (*j->p != ':') { j->bad = 1; return 0; } j->p++;
            if (!jskip_value(j)) return 0;
            jskip(j);
            if (*j->p == ',') { j->p++; continue; }
            if (*j->p == '}') { j->p++; return 1; }
            j->bad = 1; return 0;
        }
    }
    if (*j->p == '[') {
        j->p++; jskip(j);
        if (*j->p == ']') { j->p++; return 1; }
        for (;;) {
            if (!jskip_value(j)) return 0;
            jskip(j);
            if (*j->p == ',') { j->p++; continue; }
            if (*j->p == ']') { j->p++; return 1; }
            j->bad = 1; return 0;
        }
    }
    if (strncmp(j->p, "true", 4) == 0) { j->p += 4; return 1; }
    if (strncmp(j->p, "false", 5) == 0) { j->p += 5; return 1; }
    if (strncmp(j->p, "null", 4) == 0) { j->p += 4; return 1; }
    return jnum(j, &v);
}

typedef struct {
    char jenis[64];
    double a, b, c, dens;
    int ha, hb, hc, hdens;
    double dim[8];
    int ndim;
} ObjIn;

static int jparse_obj(JP *j, ObjIn *o) {
    char key[64]; double v;
    memset(o, 0, sizeof(*o));
    jskip(j);
    if (*j->p != '{') { j->bad = 1; return 0; }
    j->p++; jskip(j);
    if (*j->p == '}') { j->p++; return 1; }
    for (;;) {
        if (!jstr(j, key, sizeof(key))) return 0;
        jskip(j); if (*j->p != ':') { j->bad = 1; return 0; } j->p++;
        jskip(j);
        if (strcmp(key, "jenis") == 0) {
            if (!jstr(j, o->jenis, sizeof(o->jenis))) return 0;
        } else if (strcmp(key, "a") == 0 || strcmp(key, "x") == 0) {
            if (!jnum(j, &v)) return 0;
            o->a = v; o->ha = 1;
        } else if (strcmp(key, "b") == 0 || strcmp(key, "y") == 0) {
            if (!jnum(j, &v)) return 0;
            o->b = v; o->hb = 1;
        } else if (strcmp(key, "c") == 0 || strcmp(key, "z") == 0) {
            if (!jnum(j, &v)) return 0;
            o->c = v; o->hc = 1;
        } else if (strcmp(key, "r") == 0 || strcmp(key, "jari") == 0 || strcmp(key, "jari_jari") == 0) {
            if (!jnum(j, &v)) return 0;
            o->a = v; o->ha = 1;
        } else if (strcmp(key, "t") == 0 || strcmp(key, "tinggi") == 0) {
            if (!jnum(j, &v)) return 0;
            o->b = v; o->hb = 1;
        } else if (strcmp(key, "bahan") == 0 || strcmp(key, "kerapatan") == 0) {
            if (!jnum(j, &v)) return 0;
            o->dens = v; o->hdens = 1;
        } else if (strcmp(key, "dimensi") == 0) {
            if (*j->p != '[') { j->bad = 1; return 0; }
            j->p++; jskip(j);
            if (*j->p == ']') { j->p++; }
            else for (;;) {
                if (!jnum(j, &v)) return 0;
                if (o->ndim < 8) o->dim[o->ndim++] = v;
                jskip(j);
                if (*j->p == ',') { j->p++; jskip(j); continue; }
                if (*j->p == ']') { j->p++; break; }
                j->bad = 1; return 0;
            }
        } else {
            if (!jskip_value(j)) return 0;
        }
        jskip(j);
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p == '}') { j->p++; return 1; }
        j->bad = 1; return 0;
    }
}

static int json_parse_all(const char *src, char *out, size_t cap, size_t *olen, double *densp) {
    JP j; j.p = src; j.bad = 0;
    double dens = 1.0;
    int root_obj = 0;
    jskip(&j);
    if (*j.p == '{') root_obj = 1;
    else if (*j.p != '[') {
        return err_out("skema-tidak-valid", "akar JSON harus objek atau array benda", 0,
                       "tulis {\"benda\":[...]} atau array benda");
    }
    if (root_obj) {
        char key[64];
        j.p++; jskip(&j);
        if (*j.p == '}') { j.bad = 1; }
        while (!j.bad && *j.p && *j.p != '}') {
            if (!jstr(&j, key, sizeof(key))) break;
            jskip(&j); if (*j.p != ':') { j.bad = 1; break; } j.p++;
            jskip(&j);
            if (strcmp(key, "bahan") == 0 || strcmp(key, "kerapatan") == 0) {
                double v;
                if (!jnum(&j, &v)) break;
                if (!ok_num(v)) return err_out("nilai-tidak-valid", "kerapatan harus > 0 dan <= 1e50", 0, "perbaiki nilai kerapatan");
                dens = v;
            } else if (strcmp(key, "bangun_stl") == 0 || strcmp(key, "bangun-stl") == 0 || strcmp(key, "stl") == 0) {
                if (!jstr(&j, stl_path, sizeof(stl_path))) break;
            } else if (strcmp(key, "benda") == 0 || strcmp(key, "objek") == 0) {
                if (*j.p != '[') { j.bad = 1; break; }
                j.p++; jskip(&j);
                if (*j.p == ']') { j.p++; }
                else {
                    for (;;) {
                        ObjIn o; double od, vol, massa, bx, by, bz, a, b, c;
                        if (!jparse_obj(&j, &o)) break;
                        od = o.hdens ? o.dens : dens;
                        if (!ok_num(od)) return err_out("nilai-tidak-valid", "kerapatan harus > 0 dan <= 1e50", 0, "perbaiki nilai kerapatan");
                        if (strcmp(o.jenis, "kotak") == 0) {
                            a = o.ha ? o.a : (o.ndim > 0 ? o.dim[0] : 0.0);
                            b = o.hb ? o.b : (o.ndim > 1 ? o.dim[1] : 0.0);
                            c = o.hc ? o.c : (o.ndim > 2 ? o.dim[2] : 0.0);
                            if (!o.ha && !o.hb && !o.hc && o.ndim >= 3) { a = o.dim[0]; b = o.dim[1]; c = o.dim[2]; }
                            if (!(ok_num(a) && ok_num(b) && ok_num(c))) return err_out("nilai-tidak-valid", "dimensi harus > 0 dan <= 1e50", 0, "perbaiki dimensi kotak");
                            vol = a * b * c; massa = vol * od; bx = a; by = b; bz = c;
                            add_benda(1, a, b, c);
                            g_tot_v += vol; g_tot_m += massa;
                            if (nbenda > 1) *olen += (size_t)snprintf(out + *olen, cap - *olen, ",");
                            *olen += (size_t)snprintf(out + *olen, cap - *olen,
                                "{\"jenis\":\"kotak\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                                vol, massa, bx, by, bz);
                        } else if (strcmp(o.jenis, "bola") == 0) {
                            a = o.ha ? o.a : (o.ndim > 0 ? o.dim[0] : 0.0);
                            if (!ok_num(a)) return err_out("nilai-tidak-valid", "jari-jari harus > 0 dan <= 1e50", 0, "perbaiki jari-jari bola");
                            vol = (4.0 / 3.0) * PI * a * a * a; massa = vol * od;
                            bx = 2.0 * a; by = bx; bz = bx;
                            add_benda(2, a, 0.0, 0.0);
                            g_tot_v += vol; g_tot_m += massa;
                            if (nbenda > 1) *olen += (size_t)snprintf(out + *olen, cap - *olen, ",");
                            *olen += (size_t)snprintf(out + *olen, cap - *olen,
                                "{\"jenis\":\"bola\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                                vol, massa, bx, by, bz);
                        } else if (strcmp(o.jenis, "silinder") == 0) {
                            a = o.ha ? o.a : (o.ndim > 0 ? o.dim[0] : 0.0);
                            b = o.hb ? o.b : (o.ndim > 1 ? o.dim[1] : 0.0);
                            if (!(ok_num(a) && ok_num(b))) return err_out("nilai-tidak-valid", "dimensi harus > 0 dan <= 1e50", 0, "perbaiki dimensi silinder");
                            vol = PI * a * a * b; massa = vol * od;
                            bx = 2.0 * a; by = bx; bz = b;
                            add_benda(3, a, b, 0.0);
                            g_tot_v += vol; g_tot_m += massa;
                            if (nbenda > 1) *olen += (size_t)snprintf(out + *olen, cap - *olen, ",");
                            *olen += (size_t)snprintf(out + *olen, cap - *olen,
                                "{\"jenis\":\"silinder\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                                vol, massa, bx, by, bz);
                        } else {
                            return err_out("jenis-tidak-dikenal", "jenis benda tidak dikenal", 0, "gunakan jenis kotak, bola, atau silinder");
                        }
                        jskip(&j);
                        if (*j.p == ',') { j.p++; jskip(&j); continue; }
                        if (*j.p == ']') { j.p++; break; }
                        j.bad = 1; break;
                    }
                }
            } else {
                if (!jskip_value(&j)) break;
            }
            jskip(&j);
            if (*j.p == ',') { j.p++; jskip(&j); continue; }
            if (*j.p == '}') { j.p++; break; }
            j.bad = 1; break;
        }
        if (j.bad) return err_out("json-tidak-valid", "masukan JSON tidak valid", 0, "perbaiki sintaks JSON atau gunakan masukan baris teks");
        jskip(&j); if (*j.p != '\0') return err_out("json-tidak-valid", "masukan JSON tidak valid", 0, "perbaiki sintaks JSON atau gunakan masukan baris teks");
    } else {
        ObjIn o; double od, vol, massa, bx, by, bz, a, b, c;
        if (*j.p != '[') return err_out("skema-tidak-valid", "akar JSON harus objek atau array benda", 0, "tulis {\"benda\":[...]} atau array benda");
        j.p++; jskip(&j);
        if (*j.p == ']') { j.p++; }
        else for (;;) {
            if (!jparse_obj(&j, &o)) break;
            od = o.hdens ? o.dens : dens;
            if (!ok_num(od)) return err_out("nilai-tidak-valid", "kerapatan harus > 0 dan <= 1e50", 0, "perbaiki nilai kerapatan");
            if (strcmp(o.jenis, "kotak") == 0) {
                a = o.ha ? o.a : (o.ndim > 0 ? o.dim[0] : 0.0);
                b = o.hb ? o.b : (o.ndim > 1 ? o.dim[1] : 0.0);
                c = o.hc ? o.c : (o.ndim > 2 ? o.dim[2] : 0.0);
                if (!o.ha && !o.hb && !o.hc && o.ndim >= 3) { a = o.dim[0]; b = o.dim[1]; c = o.dim[2]; }
                if (!(ok_num(a) && ok_num(b) && ok_num(c))) return err_out("nilai-tidak-valid", "dimensi harus > 0 dan <= 1e50", 0, "perbaiki dimensi kotak");
                vol = a * b * c; massa = vol * od; bx = a; by = b; bz = c;
                add_benda(1, a, b, c);
                g_tot_v += vol; g_tot_m += massa;
                if (nbenda > 1) *olen += (size_t)snprintf(out + *olen, cap - *olen, ",");
                *olen += (size_t)snprintf(out + *olen, cap - *olen,
                    "{\"jenis\":\"kotak\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                    vol, massa, bx, by, bz);
            } else if (strcmp(o.jenis, "bola") == 0) {
                a = o.ha ? o.a : (o.ndim > 0 ? o.dim[0] : 0.0);
                if (!ok_num(a)) return err_out("nilai-tidak-valid", "jari-jari harus > 0 dan <= 1e50", 0, "perbaiki jari-jari bola");
                vol = (4.0 / 3.0) * PI * a * a * a; massa = vol * od; bx = 2.0 * a; by = bx; bz = bx;
                add_benda(2, a, 0.0, 0.0);
                g_tot_v += vol; g_tot_m += massa;
                if (nbenda > 1) *olen += (size_t)snprintf(out + *olen, cap - *olen, ",");
                *olen += (size_t)snprintf(out + *olen, cap - *olen,
                    "{\"jenis\":\"bola\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                    vol, massa, bx, by, bz);
            } else if (strcmp(o.jenis, "silinder") == 0) {
                a = o.ha ? o.a : (o.ndim > 0 ? o.dim[0] : 0.0);
                b = o.hb ? o.b : (o.ndim > 1 ? o.dim[1] : 0.0);
                if (!(ok_num(a) && ok_num(b))) return err_out("nilai-tidak-valid", "dimensi harus > 0 dan <= 1e50", 0, "perbaiki dimensi silinder");
                vol = PI * a * a * b; massa = vol * od; bx = 2.0 * a; by = bx; bz = b;
                add_benda(3, a, b, 0.0);
                g_tot_v += vol; g_tot_m += massa;
                if (nbenda > 1) *olen += (size_t)snprintf(out + *olen, cap - *olen, ",");
                *olen += (size_t)snprintf(out + *olen, cap - *olen,
                    "{\"jenis\":\"silinder\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                    vol, massa, bx, by, bz);
            } else {
                return err_out("jenis-tidak-dikenal", "jenis benda tidak dikenal", 0, "gunakan jenis kotak, bola, atau silinder");
            }
            jskip(&j);
            if (*j.p == ',') { j.p++; jskip(&j); continue; }
            if (*j.p == ']') { j.p++; break; }
            j.bad = 1; break;
        }
        if (j.bad) return err_out("json-tidak-valid", "masukan JSON tidak valid", 0, "perbaiki sintaks JSON atau gunakan masukan baris teks");
        jskip(&j); if (*j.p != '\0') return err_out("json-tidak-valid", "masukan JSON tidak valid", 0, "perbaiki sintaks JSON atau gunakan masukan baris teks");
    }
    *densp = dens;
    return 0;
}

static int finish_mesh_and_output(char *out, size_t cap, size_t *olen, int root_obj, double total_v, double total_m) {
    Mesh m;
    memset(&m, 0, sizeof(m));
    int i, nt, closed, wr = 0;
    double mvol;
    for (i = 0; i < nbenda; i++) {
        if (benda[i].kind == 1) mesh_kotak(&m, benda[i].a, benda[i].b, benda[i].c);
        else if (benda[i].kind == 2) mesh_bola(&m, benda[i].a);
        else if (benda[i].kind == 3) mesh_silinder(&m, benda[i].a, benda[i].b);
    }
    nt = m.nf / 3;
    mvol = mesh_volume(&m);
    closed = mesh_closed(&m, m.nv / 3);
    if (stl_path[0] != '\0') wr = write_stl(stl_path, &m);
    if (stl_path[0] != '\0' && wr < 0) {
        free(m.v); free(m.f);
        return err_out("tulis-gagal", "gagal menulis berkas STL", 0, "periksa jalur keluaran dan izin tulis");
    }
    *olen += (size_t)snprintf(out + *olen, cap - *olen, "},");
    *olen += (size_t)snprintf(out + *olen, cap - *olen, "\"mesh\":{\"berkas\":\"%s\",\"segitiga\":%d,\"volume\":%.6f,\"tertutup\":%s}",
                              stl_path, nt, mvol, closed ? "true" : "false");
    *olen += (size_t)snprintf(out + *olen, cap - *olen, "}\n");
    (void)root_obj; (void)total_v; (void)total_m;
    free(m.v); free(m.f);
    return 0;
}

static void copiar_jalur(char *dst, size_t cap, const char *src) {
    size_t n = strlen(src);
    if (n >= cap) { n = cap - 1; }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

int main(int argc, char **argv) {
    static unsigned char in[65536];
    size_t n = 0, got;
    char *src, *p;
    char *out;
    size_t cap = 4u * 1024u * 1024u, olen = 0;
    int baris = 1, rc = 0, c;
    double dens = 1.0, total_v = 0.0, total_m = 0.0;
    char cli_stl[4096] = "";
    static const char err_besar[] = "{\"ok\":false,\"galat\":{\"kode\":\"masukan-terlalu-besar\",\"pesan\":\"masukan melebihi 65536 byte\",\"baris\":0,\"saran\":\"kirim masukan lebih pendek dari 65536 byte\"}}\n";
    static const char err_kosong[] = "{\"ok\":false,\"galat\":{\"kode\":\"tanpa-benda\",\"pesan\":\"tidak ada benda dalam masukan\",\"baris\":0,\"saran\":\"tambahkan baris kotak/bola/silinder\"}}\n";
    if (argc > 1 && strcmp(argv[1], "bangun-stl") == 0) {
        if (argc < 3) return err_out("argumen-jumlah", "bangun-stl butuh jalur berkas", 0, "jalankan: ukur bangun-stl <berkas.stl>");
        strncpy(cli_stl, argv[2], sizeof(cli_stl) - 1);
    }
    while ((got = fread(in + n, 1u, sizeof(in) - n, stdin)) > 0) {
        n += got;
        if (n == sizeof(in)) {
            c = fgetc(stdin);
            if (c != EOF) { fputs(err_besar, stdout); return 1; }
            break;
        }
    }
    src = (char *)malloc(n + 1u);
    out = (char *)malloc(cap);
    if (src == NULL || out == NULL) return 2;
    memcpy(src, in, n); src[n] = '\0';
    olen = (size_t)snprintf(out, cap, "{\"ok\":true,\"benda\":[");
    p = src;
    {
        char *q = p;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
        if (*q == '{' || *q == '[') {
            int root_obj = (*q == '{');
            int jr;
            g_tot_v = 0.0; g_tot_m = 0.0;
            jr = json_parse_all(src, out, cap, &olen, &dens);
            if (jr != 0) { free(src); free(out); return jr; }
            if (nbenda == 0) { fputs(err_kosong, stdout); free(src); free(out); return 1; }
            if (stl_path[0] == '\0') copiar_jalur(stl_path, sizeof(stl_path), cli_stl);
            olen += (size_t)snprintf(out + olen, cap - olen, "],\"total\":{\"volume\":%.6f,\"massa_g\":%.6f", g_tot_v, g_tot_m);
            if (stl_path[0] != '\0') {
                if (finish_mesh_and_output(out, cap, &olen, root_obj, g_tot_v, g_tot_m) != 0) {
                    free(src); free(out); return 1;
                }
            } else {
                olen += (size_t)snprintf(out + olen, cap - olen, "}}\n");
            }
            fwrite(out, 1u, olen, stdout);
            free(src); free(out);
            return 0;
        }
    }
    if (cli_stl[0] != '\0') copiar_jalur(stl_path, sizeof(stl_path), cli_stl);
    while (*p) {
        char *line = p;
        char *nl = strchr(p, '\n');
        char *end = nl ? nl : p + strlen(p);
        char cmd[512], t1[512], t2[512], t3[512], t4[512];
        int c1, c2, c3, c4;
        if (nl) p = nl + 1; else p = end;
        if (line == end) { baris++; continue; }
        {
            char *q = line;
            char save = *end; *end = '\0';
            next_tok(&q, cmd, sizeof(cmd));
            if (cmd[0] == '\0' || cmd[0] == '#') { *end = save; baris++; continue; }
            if (strcmp(cmd, "kotak") == 0) {
                double a = 0, b = 0, c2d = 0, vol, massa;
                c1 = next_tok(&q, t1, sizeof(t1));
                c2 = next_tok(&q, t2, sizeof(t2));
                c3 = next_tok(&q, t3, sizeof(t3));
                c4 = next_tok(&q, t4, sizeof(t4));
                if (!c1 || !c2 || !c3) rc = err_out("argumen-jumlah", "kotak butuh tiga dimensi", baris, "tulis: kotak <a> <b> <c> dalam cm");
                else if (c4) rc = err_out("argumen-jumlah", "kotak kelebihan argumen", baris, "tulis: kotak <a> <b> <c> dalam cm");
                else if (!parse_num(t1, &a) || !parse_num(t2, &b) || !parse_num(t3, &c2d)) rc = err_out("angka-tidak-valid", "dimensi kotak bukan angka valid", baris, "gunakan angka desimal seperti 10 atau 2.5");
                else if (!ok_num(a) || !ok_num(b) || !ok_num(c2d)) rc = err_out("nilai-tidak-valid", "dimensi harus > 0 dan <= 1e50", baris, "perbaiki dimensi kotak");
                else {
                    vol = a * b * c2d; massa = vol * dens;
                    add_benda(1, a, b, c2d);
                    if (nbenda > 1) olen += (size_t)snprintf(out + olen, cap - olen, ",");
                    olen += (size_t)snprintf(out + olen, cap - olen,
                        "{\"jenis\":\"kotak\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                        vol, massa, a, b, c2d);
                    total_v += vol; total_m += massa;
                }
            } else if (strcmp(cmd, "bola") == 0) {
                double r = 0, vol, massa, bx;
                c1 = next_tok(&q, t1, sizeof(t1));
                c2 = next_tok(&q, t2, sizeof(t2));
                if (!c1) rc = err_out("argumen-jumlah", "bola butuh jari-jari", baris, "tulis: bola <r> dalam cm");
                else if (c2) rc = err_out("argumen-jumlah", "bola kelebihan argumen", baris, "tulis: bola <r> dalam cm");
                else if (!parse_num(t1, &r)) rc = err_out("angka-tidak-valid", "jari-jari bola bukan angka valid", baris, "gunakan angka desimal seperti 5 atau 2.5");
                else if (!ok_num(r)) rc = err_out("nilai-tidak-valid", "jari-jari harus > 0 dan <= 1e50", baris, "perbaiki jari-jari bola");
                else {
                    vol = (4.0 / 3.0) * PI * r * r * r; massa = vol * dens; bx = 2.0 * r;
                    add_benda(2, r, 0.0, 0.0);
                    if (nbenda > 1) olen += (size_t)snprintf(out + olen, cap - olen, ",");
                    olen += (size_t)snprintf(out + olen, cap - olen,
                        "{\"jenis\":\"bola\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                        vol, massa, bx, bx, bx);
                    total_v += vol; total_m += massa;
                }
            } else if (strcmp(cmd, "silinder") == 0) {
                double r = 0, t = 0, vol, massa;
                c1 = next_tok(&q, t1, sizeof(t1));
                c2 = next_tok(&q, t2, sizeof(t2));
                c3 = next_tok(&q, t3, sizeof(t3));
                if (!c1 || !c2) rc = err_out("argumen-jumlah", "silinder butuh jari-jari dan tinggi", baris, "tulis: silinder <r> <t> dalam cm");
                else if (c3) rc = err_out("argumen-jumlah", "silinder kelebihan argumen", baris, "tulis: silinder <r> <t> dalam cm");
                else if (!parse_num(t1, &r) || !parse_num(t2, &t)) rc = err_out("angka-tidak-valid", "argumen silinder bukan angka valid", baris, "gunakan angka desimal seperti 4 atau 12.5");
                else if (!ok_num(r) || !ok_num(t)) rc = err_out("nilai-tidak-valid", "dimensi harus > 0 dan <= 1e50", baris, "perbaiki dimensi silinder");
                else {
                    vol = PI * r * r * t; massa = vol * dens;
                    add_benda(3, r, t, 0.0);
                    if (nbenda > 1) olen += (size_t)snprintf(out + olen, cap - olen, ",");
                    olen += (size_t)snprintf(out + olen, cap - olen,
                        "{\"jenis\":\"silinder\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                        vol, massa, 2.0 * r, 2.0 * r, t);
                    total_v += vol; total_m += massa;
                }
            } else if (strcmp(cmd, "bahan") == 0) {
                double v = 0; int ok = 0;
                next_tok(&q, t1, sizeof(t1)); next_tok(&q, t2, sizeof(t2));
                next_tok(&q, t3, sizeof(t3)); next_tok(&q, t4, sizeof(t4));
                if (strcmp(t1, "kerapatan") == 0 && parse_num(t2, &v) && ok_num(v)) { dens = v; ok = 1; }
                else if (parse_num(t1, &v) && ok_num(v)) { dens = v; ok = 1; }
                else if (t2[0] != '\0' && parse_num(t2, &v) && ok_num(v)) { dens = v; ok = 1; }
                if (!ok) rc = err_out("bahan-tidak-valid", "kerapatan bahan tidak valid", baris, "tulis: bahan <kerapatan> [nama], mis. bahan 1.24 atau bahan kerapatan 1.24 plastik");
            } else if (strcmp(cmd, "bangun-stl") == 0) {
                c1 = next_tok(&q, t1, sizeof(t1));
                c2 = next_tok(&q, t2, sizeof(t2));
                if (!c1) rc = err_out("argumen-jumlah", "bangun-stl butuh jalur berkas", baris, "tulis: bangun-stl <berkas.stl>");
                else if (c2) rc = err_out("argumen-jumlah", "bangun-stl kelebihan argumen", baris, "tulis: bangun-stl <berkas.stl>");
                else strncpy(stl_path, t1, sizeof(stl_path) - 1);
            } else {
                rc = err_out("jenis-tidak-dikenal", "perintah tidak dikenal", baris, "gunakan kotak, bola, silinder, atau bahan");
            }
            *end = save;
        }
        if (rc != 0) { free(src); free(out); return rc; }
        baris++;
    }
    if (nbenda == 0) { fputs(err_kosong, stdout); free(src); free(out); return 1; }
    if (stl_path[0] != '\0') {
        olen += (size_t)snprintf(out + olen, cap - olen, "],\"total\":{\"volume\":%.6f,\"massa_g\":%.6f", total_v, total_m);
        {
            Mesh m; memset(&m, 0, sizeof(m));
            int j, nt, closed, wr;
            double mvol;
            for (j = 0; j < nbenda; j++) {
                if (benda[j].kind == 1) mesh_kotak(&m, benda[j].a, benda[j].b, benda[j].c);
                else if (benda[j].kind == 2) mesh_bola(&m, benda[j].a);
                else if (benda[j].kind == 3) mesh_silinder(&m, benda[j].a, benda[j].b);
            }
            nt = m.nf / 3;
            mvol = mesh_volume(&m);
            closed = mesh_closed(&m, m.nv / 3);
            wr = write_stl(stl_path, &m);
            if (wr < 0) { free(m.v); free(m.f); free(src); free(out); return err_out("tulis-gagal", "gagal menulis berkas STL", 0, "periksa jalur keluaran dan izin tulis"); }
            olen += (size_t)snprintf(out + olen, cap - olen, "},\"mesh\":{\"berkas\":\"%s\",\"segitiga\":%d,\"volume\":%.6f,\"tertutup\":%s}}\n",
                                     stl_path, nt, mvol, closed ? "true" : "false");
            free(m.v); free(m.f);
        }
    } else {
        olen += (size_t)snprintf(out + olen, cap - olen, "],\"total\":{\"volume\":%.6f,\"massa_g\":%.6f}}\n", total_v, total_m);
    }
    fwrite(out, 1u, olen, stdout);
    free(src); free(out);
    return 0;
}
