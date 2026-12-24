/* Implementasi acuan C untuk ukur (pembanding fixture; bukan bagian rilis Alir). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#define PI 3.14159265358979323846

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

int main(void) {
    static unsigned char in[65536];
    size_t n = 0, got;
    char *src, *p;
    char *out;
    size_t cap = 4u * 1024u * 1024u, olen = 0;
    int baris = 1, nbenda = 0, rc = 0, c;
    double dens = 1.0, total_v = 0.0, total_m = 0.0;
    static const char err_besar[] = "{\"ok\":false,\"galat\":{\"kode\":\"masukan-terlalu-besar\",\"pesan\":\"masukan melebihi 65536 byte\",\"baris\":0,\"saran\":\"kirim masukan lebih pendek dari 65536 byte\"}}\n";
    static const char err_kosong[] = "{\"ok\":false,\"galat\":{\"kode\":\"tanpa-benda\",\"pesan\":\"tidak ada benda dalam masukan\",\"baris\":0,\"saran\":\"tambahkan baris kotak/bola/silinder\"}}\n";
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
                double a = 0, b = 0, c2 = 0, vol, massa;
                c1 = next_tok(&q, t1, sizeof(t1));
                c2 = next_tok(&q, t2, sizeof(t2));
                c3 = next_tok(&q, t3, sizeof(t3));
                c4 = next_tok(&q, t4, sizeof(t4));
                if (!c1 || !c2 || !c3) rc = err_out("argumen-jumlah", "kotak butuh tiga dimensi", baris, "tulis: kotak <a> <b> <c> dalam cm");
                else if (c4) rc = err_out("argumen-jumlah", "kotak kelebihan argumen", baris, "tulis: kotak <a> <b> <c> dalam cm");
                else if (!parse_num(t1, &a) || !parse_num(t2, &b) || !parse_num(t3, &c2)) rc = err_out("angka-tidak-valid", "dimensi kotak bukan angka valid", baris, "gunakan angka desimal seperti 10 atau 2.5");
                else if (!ok_num(a) || !ok_num(b) || !ok_num(c2)) rc = err_out("nilai-tidak-valid", "dimensi harus > 0 dan <= 1e50", baris, "perbaiki dimensi kotak");
                else {
                    vol = a * b * c2; massa = vol * dens;
                    if (nbenda > 0) olen += (size_t)snprintf(out + olen, cap - olen, ",");
                    olen += (size_t)snprintf(out + olen, cap - olen,
                        "{\"jenis\":\"kotak\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                        vol, massa, a, b, c2);
                    total_v += vol; total_m += massa; nbenda++;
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
                    if (nbenda > 0) olen += (size_t)snprintf(out + olen, cap - olen, ",");
                    olen += (size_t)snprintf(out + olen, cap - olen,
                        "{\"jenis\":\"bola\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                        vol, massa, bx, bx, bx);
                    total_v += vol; total_m += massa; nbenda++;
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
                    if (nbenda > 0) olen += (size_t)snprintf(out + olen, cap - olen, ",");
                    olen += (size_t)snprintf(out + olen, cap - olen,
                        "{\"jenis\":\"silinder\",\"volume\":%.6f,\"massa_g\":%.6f,\"kotak_pembatas\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f}}",
                        vol, massa, 2.0 * r, 2.0 * r, t);
                    total_v += vol; total_m += massa; nbenda++;
                }
            } else if (strcmp(cmd, "bahan") == 0) {
                double v = 0;
                int ok = 0;
                next_tok(&q, t1, sizeof(t1)); next_tok(&q, t2, sizeof(t2));
                next_tok(&q, t3, sizeof(t3)); next_tok(&q, t4, sizeof(t4));
                if (strcmp(t1, "kerapatan") == 0 && parse_num(t2, &v) && ok_num(v)) { dens = v; ok = 1; }
                else if (parse_num(t1, &v) && ok_num(v)) { dens = v; ok = 1; }
                else if (t2[0] != '\0' && parse_num(t2, &v) && ok_num(v)) { dens = v; ok = 1; }
                if (!ok) rc = err_out("bahan-tidak-valid", "kerapatan bahan tidak valid", baris, "tulis: bahan <kerapatan> [nama], mis. bahan 1.24 atau bahan kerapatan 1.24 plastik");
            } else {
                rc = err_out("jenis-tidak-dikenal", "perintah tidak dikenal", baris, "gunakan kotak, bola, silinder, atau bahan");
            }
            *end = save;
        }
        if (rc != 0) { free(src); free(out); return rc; }
        baris++;
    }
    if (nbenda == 0) { fputs(err_kosong, stdout); free(src); free(out); return 1; }
    olen += (size_t)snprintf(out + olen, cap - olen, "],\"total\":{\"volume\":%.6f,\"massa_g\":%.6f}}\n", total_v, total_m);
    fwrite(out, 1u, olen, stdout);
    free(src); free(out);
    return 0;
}
