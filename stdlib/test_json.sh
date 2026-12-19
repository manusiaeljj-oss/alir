#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/.." && pwd)"
cc="${CC:-gcc}"
compiler="$root/selfhost/build/alir-standalone"

if [ ! -x "$compiler" ]; then
    "$root/selfhost/standalone.sh" >/dev/null
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

asan_ok=0
printf 'int main(void){return 0;}\n' > "$tmp/probe.c"
if "$cc" -fsanitize=address "$tmp/probe.c" -o "$tmp/probe" 2>/dev/null &&
   "$tmp/probe" >/dev/null 2>&1; then
    asan_ok=1
fi
if [ "$asan_ok" -eq 1 ]; then
    san="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
    san_label="ASan + UBSan"
else
    san="-fsanitize=undefined -fno-omit-frame-pointer -g"
    san_label="UBSan"
fi

sed "s|__HERE__|$here|g" > "$tmp/test_json.alir" <<'ALIR'
impor "__HERE__/json.alir";

# 1. Builder & Escaper
state b: teks = json_objek_awal();
b = json_tambah_teks(b, "status", "ok");
b = json_tambah_int(b, "total", 12);
b = json_objek_tutup(b);
cetak_teks(b);
bebas_teks(b);

state b2: teks = json_objek_awal();
b2 = json_tambah_teks(b2, "pesan", "halo \"alir\"\\baris\n\t!");
b2 = json_tambah_bool(b2, "aktif", benar);
b2 = json_tambah_bool(b2, "gagal", salah);
b2 = json_tambah_int(b2, "min", 0 - 9223372036854775807 - 1);
b2 = json_objek_tutup(b2);
cetak_teks(b2);

# 2. Extractor dari hasil builder (roundtrip escape & INT64_MIN)
state r_pesan: HasilJsonTeks = json_ambil_teks(b2, "pesan");
state v_pesan: teks = r_pesan.nilai;
jika (r_pesan.ditemukan && teks_eq(v_pesan, "halo \"alir\"\\baris\n\t!")) {
    cetak(1);
} selain {
    cetak(0);
}
bebas_teks(v_pesan);

state r_min: HasilJsonInt = json_ambil_int(b2, "min");
jika (r_min.ditemukan && r_min.nilai == 0 - 9223372036854775807 - 1) {
    cetak(1);
} selain {
    cetak(0);
}
bebas_teks(b2);

# 3. Objek bersarang (nested object & array harus dilewati tanpa salah cocok)
state nested: teks = "{\"meta\":{\"nilai\":999,\"tags\":[1,2,{\"nilai\":77}]},\"nilai\":42,\"nama\":\"a\\\"b\"}";
state rn: HasilJsonInt = json_ambil_int(nested, "nilai");
jika (rn.ditemukan) {
    cetak(rn.nilai);
} selain {
    cetak(-1);
}
state rnama: HasilJsonTeks = json_ambil_teks(nested, "nama");
state v_nama: teks = rnama.nilai;
cetak_teks(v_nama);
bebas_teks(v_nama);

# 4. Kunci tidak ditemukan & objek kosong
state rk_miss: HasilJsonInt = json_ambil_int("{\"x\":1}", "nilai");
jika (rk_miss.ditemukan == salah) {
    cetak(1);
} selain {
    cetak(0);
}
state rt_empty: HasilJsonTeks = json_ambil_teks("{}", "a");
state v_empty: teks = rt_empty.nilai;
jika (rt_empty.ditemukan == salah && panjang(v_empty) == 0) {
    cetak(1);
} selain {
    cetak(0);
}
bebas_teks(v_empty);

# 5. Angka negatif besar, INT64_MAX, dan overflow (harus ditolak)
state r_max: HasilJsonInt = json_ambil_int("{\"v\":9223372036854775807}", "v");
jika (r_max.ditemukan && r_max.nilai == 9223372036854775807) {
    cetak(1);
} selain {
    cetak(0);
}
state r_ovf: HasilJsonInt = json_ambil_int("{\"v\":9223372036854775808}", "v");
jika (r_ovf.ditemukan == salah) {
    cetak(1);
} selain {
    cetak(0);
}
state r_flt: HasilJsonInt = json_ambil_int("{\"v\":3.14}", "v");
jika (r_flt.ditemukan == salah) {
    cetak(1);
} selain {
    cetak(0);
}

# 6. JSON tidak valid & input kosong
state inv1: HasilJsonInt = json_ambil_int("", "nilai");
state inv2: HasilJsonInt = json_ambil_int("{\"nilai\":42,}", "nilai");
state inv3: HasilJsonInt = json_ambil_int("{\"nilai\":42} sampah", "nilai");
state inv4: HasilJsonInt = json_ambil_int("{\"a\":{\"x\":1,\"nilai\":42}", "nilai");
state inv5: HasilJsonTeks = json_ambil_teks("{\"a\":\"tutup_hilang", "a");
state v_inv5: teks = inv5.nilai;
bebas_teks(v_inv5);
jika (inv1.ditemukan == salah && inv2.ditemukan == salah && inv3.ditemukan == salah && inv4.ditemukan == salah && inv5.ditemukan == salah) {
    cetak(1);
} selain {
    cetak(0);
}

# 7. Stress loop 2000x build + parse untuk uji kebocoran memori
state iter: int = 0;
selama (iter < 2000) {
    state jb: teks = json_objek_awal();
    jb = json_tambah_int(jb, "nilai", iter);
    jb = json_tambah_teks(jb, "tag", "uji\"loop");
    jb = json_objek_tutup(jb);
    state ri: HasilJsonInt = json_ambil_int(jb, "nilai");
    state rt: HasilJsonTeks = json_ambil_teks(jb, "tag");
    state vt: teks = rt.nilai;
    jika (ri.ditemukan == salah || ri.nilai != iter || rt.ditemukan == salah || teks_eq(vt, "uji\"loop") == salah) {
        cetak(999999);
        keluar(1);
    }
    bebas_teks(vt);
    bebas_teks(jb);
    iter = iter + 1;
}
cetak(2000);

# 8. Escaper: byte kontrol (\b, \f, NUL, kontrol lain), UTF-8, batas chunk >250
state ctrl_arr: int[5] = {8, 12, 0, 1, 127};
state ctrl_src: teks = teks_dari_arr(ctrl_arr, 0, 5);
state ctrl_esc: teks = json_escape(ctrl_src);
state ctrl_exp_arr: int[17] = {92,98,92,102,92,117,48,48,48,48,92,117,48,48,48,49,127};
state ctrl_exp: teks = teks_dari_arr(ctrl_exp_arr, 0, 17);
jika (panjang(ctrl_esc) == 17 && teks_eq(ctrl_esc, ctrl_exp)) {
    cetak(1);
} selain {
    cetak(0);
}
state ctrl_key: teks = "k\"\\\n";
state ctrl_b: teks = json_objek_awal();
ctrl_b = json_tambah_teks(ctrl_b, ctrl_key, ctrl_src);
ctrl_b = json_objek_tutup(ctrl_b);
state ctrl_r: HasilJsonTeks = json_ambil_teks(ctrl_b, ctrl_key);
state ctrl_v: teks = ctrl_r.nilai;
jika (ctrl_r.ditemukan && panjang(ctrl_v) == 5 && teks_eq(ctrl_v, ctrl_src)) {
    cetak(1);
} selain {
    cetak(0);
}
bebas_teks(ctrl_v);
bebas_teks(ctrl_b);
bebas_teks(ctrl_exp);
bebas_teks(ctrl_esc);
bebas_teks(ctrl_src);

state long_arr: int[300];
state li: int = 0;
selama (li < 300) {
    jika (li % 7 == 0) {
        long_arr[li] = 1;
    } selain jika (li % 7 == 1) {
        long_arr[li] = 8;
    } selain jika (li % 7 == 2) {
        long_arr[li] = 12;
    } selain jika (li % 7 == 3) {
        long_arr[li] = 0;
    } selain jika (li % 7 == 4) {
        long_arr[li] = 195;
    } selain jika (li % 7 == 5) {
        long_arr[li] = 169;
    } selain {
        long_arr[li] = 65;
    }
    li = li + 1;
}
state long_src: teks = teks_dari_arr(long_arr, 0, 300);
state long_b: teks = json_objek_awal();
long_b = json_tambah_teks(long_b, "panjang", long_src);
long_b = json_objek_tutup(long_b);
state long_r: HasilJsonTeks = json_ambil_teks(long_b, "panjang");
state long_v: teks = long_r.nilai;
jika (long_r.ditemukan && panjang(long_v) == 300 && teks_eq(long_v, long_src)) {
    cetak(1);
} selain {
    cetak(0);
}
bebas_teks(long_v);
bebas_teks(long_b);
bebas_teks(long_src);

# 9. Unescape \uXXXX: UTF-8, surrogate pair, surrogate tunggal -> U+FFFD, kunci
state uni_json: teks = "{\"v\":\"\\u00e9 \\u20ac \\uD83D\\uDE00 \\b\\f\\u0001\\u0000 \\uD800x \\uDC00\"}";
state uni_r: HasilJsonTeks = json_ambil_teks(uni_json, "v");
state uni_v: teks = uni_r.nilai;
state uni_exp_arr: int[25] = {195,169,32,226,130,172,32,240,159,152,128,32,8,12,1,0,32,239,191,189,120,32,239,191,189};
state uni_exp: teks = teks_dari_arr(uni_exp_arr, 0, 25);
jika (uni_r.ditemukan && panjang(uni_v) == 25 && teks_eq(uni_v, uni_exp)) {
    cetak(1);
} selain {
    cetak(0);
}
bebas_teks(uni_v);
bebas_teks(uni_exp);

state key_json: teks = "{\"k\\u00e9y\":7}";
state key_name_arr: int[4] = {107, 195, 169, 121};
state key_name: teks = teks_dari_arr(key_name_arr, 0, 4);
state key_r: HasilJsonInt = json_ambil_int(key_json, key_name);
jika (key_r.ditemukan && key_r.nilai == 7) {
    cetak(1);
} selain {
    cetak(0);
}
bebas_teks(key_name);
ALIR

"$compiler" "$tmp/test_json.alir" > "$tmp/test_json.c"
"$cc" -std=c11 -O1 -Wall -Wextra -Werror $san "$tmp/test_json.c" -o "$tmp/test_json"
out="$("$tmp/test_json" 2>"$tmp/test_json.err")"
if grep -qE "AddressSanitizer|LeakSanitizer|runtime error" "$tmp/test_json.err"; then
    echo "FAIL stdlib/json sanitizer:"
    cat "$tmp/test_json.err"
    exit 1
fi

expected=$'{"status":"ok","total":12}\n{"pesan":"halo \\"alir\\"\\\\baris\\n\\t!","aktif":true,"gagal":false,"min":-9223372036854775808}\n1\n1\n42\na"b\n1\n1\n1\n1\n1\n1\n2000\n1\n1\n1\n1\n1'
if [ "$out" != "$expected" ]; then
    echo "FAIL stdlib/json output mismatch:"
    diff -u <(printf '%s\n' "$expected") <(printf '%s\n' "$out") || true
    exit 1
fi

# Pastikan stage0 (jika ada) juga menghasilkan output identik
if [ -x "$root/selfhost/stage0" ]; then
    "$root/selfhost/stage0" "$tmp/test_json.alir" "$tmp/test_json_st0.c"
    "$cc" -std=c11 -O1 -Wall -Wextra -Werror $san "$tmp/test_json_st0.c" -o "$tmp/test_json_st0"
    out_st0="$("$tmp/test_json_st0" 2>"$tmp/test_json_st0.err")"
    if [ "$out_st0" != "$expected" ] || grep -qE "AddressSanitizer|LeakSanitizer|runtime error" "$tmp/test_json_st0.err"; then
        echo "FAIL stdlib/json stage0 mismatch or sanitizer error"
        exit 1
    fi
fi

echo "PASS stdlib/json (all checks + $san_label)"
