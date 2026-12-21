#!/usr/bin/env bash
# Uji perilaku kecil untuk paket rilis. Dipanggil oleh `make check`.
# Pemakaian: release-check.sh <path-alir> <cc> <cflags>
set -u
alir="$1"; cc="$2"; cflags="$3"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
fail=0

build() { # build <nama>  (sumber: $tmp/<nama>.alir)
  "$alir" "$tmp/$1.alir" > "$tmp/$1.c" 2>"$tmp/$1.err" || return 1
  # shellcheck disable=SC2086
  "$cc" $cflags "$tmp/$1.c" -o "$tmp/$1" 2>"$tmp/$1.ccerr" || return 2
}
expect_out() { # expect_out <nama> <keluaran-yang-diharapkan>
  if ! build "$1"; then echo "FAIL $1: gagal build"; fail=1; return; fi
  got="$("$tmp/$1" 2>&1)"
  if [ "$got" != "$2" ]; then echo "FAIL $1: dapat '$got', harap '$2'"; fail=1; else echo "ok   $1"; fi
}
expect_runtime_error() { # expect_runtime_error <nama> <potongan-pesan>
  if ! build "$1"; then echo "FAIL $1: gagal build"; fail=1; return; fi
  got="$("$tmp/$1" 2>&1)"; rc=$?
  if [ $rc -eq 0 ] || ! printf '%s' "$got" | grep -q "$2"; then echo "FAIL $1: rc=$rc '$got'"; fail=1; else echo "ok   $1"; fi
}
expect_compile_error() { # expect_compile_error <nama> <potongan-pesan>
  if "$alir" "$tmp/$1.alir" >/dev/null 2>"$tmp/$1.err"; then echo "FAIL $1: seharusnya ditolak"; fail=1
  elif ! grep -q "$2" "$tmp/$1.err"; then echo "FAIL $1: pesan '$(cat "$tmp/$1.err")'"; fail=1
  else echo "ok   $1"; fi
}

cat > "$tmp/struct_enum.alir" <<'A'
struktur P { x: int; y: int; }
enum W { A, B }
fungsi fib(n: int) -> int { jika (n < 2) { kembali n; } kembali fib(n - 1) + fib(n - 2); }
state p: P;
state w: W;
p.x = 3; p.y = 4;
w = B;
cetak(p.x * p.y);
cetak(fib(20));
jika (w == B) { cetak(1); }
A
expect_out struct_enum "12
6765
1"

printf 'fungsi dua() -> int { kembali 2; }\n' > "$tmp/lib.alir"
printf 'impor "lib.alir";\ncetak(dua());\n' > "$tmp/impor.alir"
expect_out impor "2"

printf 'state a: int[3];\nstate k: int;\nk = 5;\na[k] = 1;\n' > "$tmp/index.alir"
expect_runtime_error index "index out of range"

printf 'state x: int;\nx = 9223372036854775807;\nx = x + 1;\ncetak(x);\n' > "$tmp/overflow.alir"
expect_runtime_error overflow "integer overflow"

printf 'state x: int;\nx = 0;\ncetak(10 / x);\n' > "$tmp/bagi0.alir"
expect_runtime_error bagi0 "division by zero"

printf 'state s: teks;\ns = teks_salin("ab");\nbebas_teks(s);\ncetak_teks(s);\n' > "$tmp/uaf.alir"
expect_runtime_error uaf "null text"

printf 'cetak(1 +);\n' > "$tmp/sintaks.alir"
expect_compile_error sintaks "expected expression"

printf 'state x: int;\nx = "a";\n' > "$tmp/tipe.alir"
expect_compile_error tipe "type mismatch"

if [ $fail -ne 0 ]; then echo "check GAGAL"; exit 1; fi
echo "check OK"
