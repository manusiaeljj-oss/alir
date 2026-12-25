#!/usr/bin/env bash
# Uji Fase 3 v3.7: ambil_env/ada_file (ADR 0018), differential interp == C.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
case "$alir" in /*) ;; *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;; esac
cc="${CC:-cc}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
fail=0; pass=0
ok(){ pass=$((pass+1)); }
bad(){ echo "FAIL: $*" >&2; fail=$((fail+1)); }

mkdir -p "$tmp/dir"
printf 'abc' > "$tmp/file"
ln -sf "$tmp/file" "$tmp/link"
ln -sf "$tmp/tidak-ada" "$tmp/broken"

cat > "$tmp/mod.alir" <<ALIR
publik fungsi env_via_mod(xs: int[]) -> int {
    kembali ambil_env("ALIR_T_A", xs, 8);
}
publik fungsi ada_via_mod(p: teks) -> int {
    kembali ada_file(p);
}
ALIR
cat > "$tmp/env.alir" <<ALIR
impor "$tmp/mod.alir";
fungsi bb(b: bool) -> int { jika (b) { kembali 1; } kembali 0; }
fungsi cek_slice(xs: int[]) -> int {
    state r: int = ambil_env("ALIR_T_A", xs, 8);
    cetak(xs[0]); cetak(xs[1]);
    kembali r;
}
state a: int[8];
state ii: int = 0;
selama (ii < 8) { a[ii] = 65 + ii; ii = ii + 1; }
cetak(ambil_env("ALIR_T_A", a, 8));
cetak(a[0]); cetak(a[1]); cetak(a[2]); cetak(a[3]);
cetak(ambil_env("ALIR_T_EMPTY", a, 8));
cetak(ambil_env("ALIR_T_NOPE_XYZ", a, 8));
ii = 0;
selama (ii < 8) { a[ii] = 65 + ii; ii = ii + 1; }
cetak(ambil_env("ALIR_T_LONG", a, 2));
cetak(a[0]); cetak(a[1]); cetak(a[2]);
cetak(ambil_env("ALIR_T_A", a, -1));
cetak(ambil_env("ALIR_T_A", a, 9));
cetak(ambil_env("", a, 8));
cetak(ambil_env("ALIR_T_A", a, 0));
cetak(ambil_env("A=B", a, 8));
state ns: int[1] = {0};
cetak(ambil_env("ALIR_T_ZERO", ns, 0));
cetak(cek_slice(a));
cetak(env_via_mod(a));
cetak(ada_via_mod("$tmp/file"));
state nt: teks = "\0x";
cetak(ambil_env(nt, a, 8));
cetak(ada_file("$tmp/file"));
cetak(ada_file("$tmp/dir"));
cetak(ada_file("$tmp/link"));
cetak(ada_file("$tmp/broken"));
cetak(ada_file("$tmp/tidak-ada"));
cetak(ada_file(""));
cetak(ada_file(nt));
state big: teks = "";
state j: int = 0;
selama (j < 8193) { big = teks_gabung(big, "x"); j = j + 1; }
cetak(ada_file(big));
cetak(ambil_env(big, a, 8));
ALIR
for flags in "" "--no-unboxed" "--no-opt"; do
    set +e
    ALIR_T_A=hello ALIR_T_EMPTY= ALIR_T_LONG=abcdefgh ALIR_T_ZERO= \
        "$alir" $flags "$tmp/env.alir" > "$tmp/i.out" 2> "$tmp/i.err"; ri=$?
    "$alir" $flags --emit-c "$tmp/env.alir" > "$tmp/env.c" 2> "$tmp/e.err"; em=$?
    if [ $em -eq 0 ]; then "$cc" -std=c11 -O0 -Wall -Wextra -Werror -I"$v3" "$tmp/env.c" -o "$tmp/env.bin" 2> "$tmp/cc.err"; ccrc=$?; else ccrc=99; fi
    if [ $ccrc -eq 0 ]; then
        ALIR_T_A=hello ALIR_T_EMPTY= ALIR_T_LONG=abcdefgh ALIR_T_ZERO= \
            "$tmp/env.bin" > "$tmp/c.out" 2> "$tmp/c.err"; rc=$?
    else rc=99; touch "$tmp/c.out" "$tmp/c.err"; fi
    set -e
    if [ $ri -eq $rc ] && [ $ri -eq 0 ] && cmp -s "$tmp/i.out" "$tmp/c.out" && cmp -s "$tmp/i.err" "$tmp/c.err" && [ $em -eq 0 ] && [ $ccrc -eq 0 ]; then
        ok
    else
        bad "env/ada_file differential gagal flags=[$flags] ri=$ri rc=$rc em=$em cc=$ccrc"
        head -5 "$tmp/e.err" "$tmp/cc.err" "$tmp/i.err" "$tmp/c.err" >&2 || true
        diff -u "$tmp/i.out" "$tmp/c.out" | head -20 >&2 || true
    fi
done
# Verifikasi eksplisit nilai yang diharapkan (baris output pertama dst).
cat > "$tmp/expect.txt" <<'EXP'
5
104
101
108
108
0
-1
-1
65
66
67
-1
-1
-1
-1
-1
0
104
101
5
5
1
-1
1
1
1
0
0
-1
-1
-1
-1
EXP
if cmp -s "$tmp/expect.txt" "$tmp/i.out"; then ok; else bad "env/ada_file nilai tidak sesuai"; diff -u "$tmp/expect.txt" "$tmp/i.out" | head -20 >&2 || true; fi

# Nama internal getenv/access pada --kompat-v02 tetap bisa dipakai kode kompat
# (dibuktikan oleh build compiler kanonik), tetapi ambil_env/ada_file ditolak.
printf 'state a: int[4];\ncetak(ambil_env("X", a, 4));\n' > "$tmp/compat1.alir"
printf 'cetak(ada_file("x"));\n' > "$tmp/compat2.alir"
printf 'cetak(jalankan("x"));\n' > "$tmp/jalankan.alir"
for f in compat1 compat2 jalankan; do
    set +e
    "$alir" $([ "$f" = jalankan ] || echo --kompat-v02) --typecheck "$tmp/$f.alir" > /dev/null 2> "$tmp/$f.err"; rc=$?
    set -e
    if [ $rc -ne 0 ]; then ok; else bad "$f seharusnya ditolak"; fi
done
echo "env_io: $pass lulus, $fail gagal"
[ $fail -eq 0 ]
