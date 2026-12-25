#!/usr/bin/env bash
# Uji Fase 1/2 v3.7: daftar_int/daftar_float native, perakit, rewind, batas memori.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
root="$(cd "$v3/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
case "$alir" in /*) ;; *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;; esac
cc="${CC:-cc}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
fail=0; pass=0
ok(){ pass=$((pass+1)); }
bad(){ echo "FAIL: $*" >&2; fail=$((fail+1)); }

cat > "$tmp/col.alir" <<'ALIR'
fungsi bb(b: bool) -> int { jika (b) { kembali 1; } kembali 0; }
fungsi isi(d: daftar_int) -> int {
    daftar_dorong(d, 9);
    kembali 0;
}
fungsi buat(n: int) -> daftar_int {
    state d: daftar_int = daftar_baru();
    daftar_dorong(d, n);
    kembali d;
}
fungsi kerja(n: int) -> int {
    state d: daftar_int = daftar_baru();
    state pb: perakit = pb_baru();
    state i: int = 0;
    selama (i < n) {
        daftar_dorong(d, i);
        pb_tambah_int(pb, i % 10);
        i = i + 1;
    }
    state t: teks = pb_ke_teks(pb);
    kembali daftar_panjang(d) + panjang(t) + daftar_ambil(d, n - 1);
}
state a: daftar_int = daftar_baru();
cetak(daftar_panjang(a));
cetak(daftar_dorong(a, 5));
cetak(daftar_dorong(a, 7));
cetak(daftar_ubah(a, 1, 42));
cetak(daftar_ambil(a, 0));
cetak(daftar_ambil(a, 1));
cetak(daftar_panjang(a));
isi(a);
cetak(daftar_ambil(a, 2));
state b: daftar_int = buat(11);
cetak(daftar_ambil(b, 0));
state f: daftar_float = daftar_f_baru();
daftar_f_dorong(f, -0.0);
daftar_f_dorong(f, float_dari_bit(1));
daftar_f_dorong(f, float_dari_bit(9218868437227405311));
daftar_f_dorong(f, 1.5);
daftar_f_ubah(f, 3, -2.25);
cetak(daftar_panjang(f));
cetak(float_bit(daftar_f_ambil(f, 0)));
cetak(float_bit(daftar_f_ambil(f, 1)));
cetak(float_bit(daftar_f_ambil(f, 2)));
cetak(float_bit(daftar_f_ambil(f, 3)));
cetak(daftar_f_panjang(f));
cetak(daftar_f_bebas(f));
state pb: perakit = pb_baru();
cetak(pb_panjang(pb));
cetak(pb_tambah_teks(pb, "a\"b\\c\n"));
cetak(pb_tambah_byte(pb, 45));
cetak(pb_tambah_int(pb, 0 - 9223372036854775807 - 1));
cetak(pb_tambah_float(pb, 3.14159, 2));
state pt: teks = pb_ke_teks(pb);
tulis_teks(pt); tulis_teks("\n");
cetak(panjang(pt));
state big: perakit = pb_baru();
state k: int = 0;
selama (k < 1000) { pb_tambah_teks(big, "0123456789"); k = k + 1; }
cetak(pb_panjang(big));
state bigt: teks = pb_ke_teks(big);
cetak(panjang(bigt));
state g: teks = "";
k = 0;
selama (k < 10) { g = teks_gabung(g, "0123456789"); k = k + 1; }
state g2: perakit = pb_baru();
k = 0;
selama (k < 10) { pb_tambah_teks(g2, "0123456789"); k = k + 1; }
cetak(bb(teks_eq(g, pb_ke_teks(g2))));
cetak(kerja(20));
cetak(daftar_bebas(a));
cetak(pb_bebas(pb));
ALIR
for flags in "" "--no-opt" "--no-unboxed" "--no-frame-rewind" "--poison-rewind"; do
    set +e
    "$alir" $flags "$tmp/col.alir" > "$tmp/i.out" 2> "$tmp/i.err"; ri=$?
    "$alir" $flags --emit-c "$tmp/col.alir" > "$tmp/col.c" 2> "$tmp/e.err"; em=$?
    if [ $em -eq 0 ]; then "$cc" -std=c11 -O0 -Wall -Wextra -Werror -I"$v3" "$tmp/col.c" -o "$tmp/col.bin" 2> "$tmp/cc.err"; ccrc=$?; else ccrc=99; fi
    if [ $ccrc -eq 0 ]; then "$tmp/col.bin" > "$tmp/c.out" 2> "$tmp/c.err"; rc=$?; else rc=99; touch "$tmp/c.out" "$tmp/c.err"; fi
    set -e
    if [ $ri -eq $rc ] && cmp -s "$tmp/i.out" "$tmp/c.out" && cmp -s "$tmp/i.err" "$tmp/c.err" && [ $em -eq 0 ] && [ $ccrc -eq 0 ]; then
        ok
    else
        bad "koleksi/perakit differential gagal flags=[$flags] ri=$ri rc=$rc em=$em cc=$ccrc"
        head -5 "$tmp/e.err" "$tmp/cc.err" "$tmp/i.err" "$tmp/c.err" >&2 || true
        diff -u "$tmp/i.out" "$tmp/c.out" | head -10 >&2 || true
    fi
done

# Panic/edge: handle basi, indeks, rentang, argumen.
mkpanic() {
    name="$1"; src="$2"; want="$3"
    printf '%s\n' "$src" > "$tmp/$name.alir"
    set +e
    "$alir" "$tmp/$name.alir" > "$tmp/$name.io" 2> "$tmp/$name.ie"; ri=$?
    "$alir" --emit-c "$tmp/$name.alir" > "$tmp/$name.c" 2>/dev/null
    "$cc" -std=c11 -O0 -Wall -Wextra -Werror -I"$v3" "$tmp/$name.c" -o "$tmp/$name.bin" 2>/dev/null
    "$tmp/$name.bin" > "$tmp/$name.co" 2> "$tmp/$name.ce"; rc=$?
    set -e
    if [ $ri -eq 70 ] && [ $rc -eq 70 ] && cmp -s "$tmp/$name.ie" "$tmp/$name.ce" && grep -qF "$want" "$tmp/$name.ie"; then
        ok
    else
        bad "panic $name gagal ri=$ri rc=$rc"
        cat "$tmp/$name.ie" "$tmp/$name.ce" >&2
    fi
}
mkpanic stale 'state d: daftar_int = daftar_baru();
daftar_bebas(d);
cetak(daftar_ambil(d, 0));' 'handle-basi'
mkpanic stalepb 'state p: perakit = pb_baru();
pb_bebas(p);
pb_tambah_teks(p, "x");' 'handle-basi'
mkpanic idx 'state d: daftar_int = daftar_baru();
cetak(daftar_ambil(d, 0));' 'indeks'
mkpanic idxneg 'state d: daftar_float = daftar_f_baru();
daftar_f_dorong(d, 1.0);
daftar_f_ubah(d, -1, 2.0);' 'indeks'
mkpanic byte_range 'state p: perakit = pb_baru();
pb_tambah_byte(p, 256);' 'rentang'
mkpanic digit 'state p: perakit = pb_baru();
pb_tambah_float(p, 1.5, 18);' 'argumen'

# Rewind datar: loop frame-aman membebaskan buffer daftar/perakit.
cat > "$tmp/loop.alir" <<'ALIR'
fungsi kerja(i: int) -> int {
    state d: daftar_int = daftar_baru();
    state j: int = 0;
    selama (j < 300) { daftar_dorong(d, j + i); j = j + 1; }
    state p: perakit = pb_baru();
    pb_tambah_teks(p, "abc");
    pb_tambah_int(p, i);
    state t: teks = pb_ke_teks(p);
    kembali daftar_panjang(d) + panjang(t);
}
state i: int = 0;
state acc: int = 0;
selama (i < 400) { acc = acc + kerja(i); i = i + 1; }
cetak(acc);
ALIR
"$alir" --mem-stats --emit-c "$tmp/loop.alir" > "$tmp/loop.c" 2> "$tmp/loop.ce" &&
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I"$v3" "$tmp/loop.c" -o "$tmp/loop.bin" 2> "$tmp/loop.cc" &&
"$tmp/loop.bin" > "$tmp/loop.out" 2> "$tmp/loop.stats" || true
if grep -qE '^alir-stats: .*rewind=[1-9][0-9]* .*daftar=[1-9][0-9]* daftar_bytes=[1-9][0-9]*$' "$tmp/loop.stats"; then ok; else bad "loop rewind tidak melaporkan rewind/daftar"; cat "$tmp/loop.stats" >&2; fi
if "$alir" --explain-memory "$tmp/loop.alir" 2>&1 | grep -q 'aktif \[kerja\]'; then ok; else bad "--explain-memory kerja tidak aktif"; fi
cat > "$tmp/retlist.alir" <<'ALIR'
fungsi buat() -> daftar_int { state d: daftar_int = daftar_baru(); daftar_dorong(d, 1); kembali d; }
cetak(daftar_ambil(buat(), 0));
ALIR
if "$alir" --explain-memory "$tmp/retlist.alir" 2>&1 | grep -q 'dimatikan: tipe kembalian'; then ok; else bad "--explain-memory return daftar tidak mematikan rewind"; fi

# Batas memori runtime: loop rewind tetap muat; tanpa rewind melewati batas.
set +e
ALIR_MEM_LIMIT_BYTES=7000 "$tmp/loop.bin" > /dev/null 2> "$tmp/lim1.err"; r1=$?
"$alir" --no-frame-rewind --emit-c "$tmp/loop.alir" > "$tmp/loopn.c" 2>/dev/null
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I"$v3" "$tmp/loopn.c" -o "$tmp/loopn.bin" 2>/dev/null
ALIR_MEM_LIMIT_BYTES=7000 "$tmp/loopn.bin" > /dev/null 2> "$tmp/lim2.err"; r2=$?
set -e
if [ $r1 -eq 0 ] && [ $r2 -eq 70 ] && grep -qF 'alir panic [alokasi]' "$tmp/lim2.err"; then ok; else bad "batas memori daftar/perakit r1=$r1 r2=$r2"; head -3 "$tmp/lim1.err" "$tmp/lim2.err" >&2; fi

# Dialek --kompat-v02 tidak mengenal tipe/builtin baru.
printf 'state d: daftar_float = daftar_f_baru();\n' > "$tmp/compat.alir"
set +e
"$alir" --kompat-v02 --typecheck "$tmp/compat.alir" > /dev/null 2> "$tmp/compat.err"; rc=$?
set -e
if [ $rc -ne 0 ]; then ok; else bad "--kompat-v02 menerima daftar_f_baru"; fi

echo "collections: $pass lulus, $fail gagal"
[ $fail -eq 0 ]
