#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

failures=0
count=0

check_case() {
    name="$1"
    expected_exit="$2"
    expected_out="$3"
    expected_err="$4"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in alir-compiler stage0; do
        count=$((count + 1))
        if [ "$compiler" = stage0 ]; then
            "$here/stage0" "$src" "$tmp/$name.$compiler.c" \
                2>"$tmp/$name.$compiler.cerr" || {
                echo "FAIL $name/$compiler: compile"
                failures=$((failures + 1))
                continue
            }
        else
            "$here/alir-compiler" "$src" >"$tmp/$name.$compiler.c" \
                2>"$tmp/$name.$compiler.cerr" || {
                echo "FAIL $name/$compiler: compile"
                failures=$((failures + 1))
                continue
            }
        fi
        if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
            "$tmp/$name.$compiler.c" -o "$tmp/$name.$compiler" \
            2>"$tmp/$name.$compiler.gcc"; then
            echo "FAIL $name/$compiler: gcc rejected output"
            cat "$tmp/$name.$compiler.gcc"
            failures=$((failures + 1))
            continue
        fi
        set +e
        "$tmp/$name.$compiler" >"$tmp/$name.$compiler.out" \
            2>"$tmp/$name.$compiler.err"
        actual_exit=$?
        set -e
        actual_out="$(cat "$tmp/$name.$compiler.out")"
        actual_err="$(cat "$tmp/$name.$compiler.err")"
        if [ "$actual_exit" != "$expected_exit" ] ||
           [ "$actual_out" != "$expected_out" ] ||
           [ "$actual_err" != "$expected_err" ]; then
            echo "FAIL $name/$compiler: exit=$actual_exit out=[$actual_out] err=[$actual_err]"
            echo "     expected exit=$expected_exit out=[$expected_out] err=[$expected_err]"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

# Compile-time rejection: both compilers must refuse the program and mention
# the expected phrase on stderr.
check_reject() {
    name="$1"
    phrase="$2"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in alir-compiler stage0; do
        count=$((count + 1))
        set +e
        if [ "$compiler" = stage0 ]; then
            "$here/stage0" "$src" "$tmp/$name.$compiler.c" 2>"$tmp/$name.$compiler.cerr"
        else
            "$here/alir-compiler" "$src" >"$tmp/$name.$compiler.c" 2>"$tmp/$name.$compiler.cerr"
        fi
        rc=$?
        set -e
        if [ "$rc" -eq 0 ]; then
            echo "FAIL $name/$compiler: program was accepted"
            failures=$((failures + 1))
        elif ! grep -q "$phrase" "$tmp/$name.$compiler.cerr"; then
            echo "FAIL $name/$compiler: stderr missing '$phrase': $(cat "$tmp/$name.$compiler.cerr")"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

# --- tulis_byte: only 0..255 is a byte ---
check_case tulis-byte-valid 0 "A" "" <<'EOF'
tulis_byte(65);
EOF

check_case tulis-byte-256 1 "" "alir: tulis_byte out of range (baris 1)" <<'EOF'
tulis_byte(256);
EOF

check_case tulis-byte-negative 1 "" "alir: tulis_byte out of range (baris 1)" <<'EOF'
tulis_byte(0 - 1);
EOF

# 4294967361 = 2^32 + 65: a silent (int) truncation would print "A".
check_case tulis-byte-truncation 1 "" "alir: tulis_byte out of range (baris 1)" <<'EOF'
tulis_byte(4294967361);
EOF

# --- keluar: exit status is 0..255 ---
check_case keluar-zero 0 "" "" <<'EOF'
keluar(0);
EOF

check_case keluar-seven 7 "" "" <<'EOF'
keluar(7);
EOF

check_case keluar-255 255 "" "" <<'EOF'
keluar(255);
EOF

# 256 would wrap to 0 (success) at the OS level.
check_case keluar-256 1 "" "alir: keluar out of range (baris 1)" <<'EOF'
keluar(256);
EOF

check_case keluar-negative 1 "" "alir: keluar out of range (baris 1)" <<'EOF'
keluar(0 - 1);
EOF

# (int)4294967296 is 0: a silent truncation would report success.
check_case keluar-truncation 1 "" "alir: keluar out of range (baris 1)" <<'EOF'
keluar(4294967296);
EOF

# --- reserved names ---
check_reject reserved-func-builtin "reserved" <<'EOF'
fungsi cetak(x: int) -> int {
    kembali x + 100;
}
cetak(5);
EOF

check_reject reserved-func-daftar "reserved" <<'EOF'
fungsi daftar_baru() -> int {
    kembali 1;
}
cetak(daftar_baru());
EOF

check_reject reserved-func-main "reserved" <<'EOF'
fungsi main() -> int {
    kembali 1;
}
cetak(main());
EOF

check_reject reserved-func-libc "reserved" <<'EOF'
fungsi printf(x: int) -> int {
    kembali x;
}
cetak(printf(1));
EOF

check_reject reserved-func-alir-prefix "reserved" <<'EOF'
fungsi alir_helper() -> int {
    kembali 1;
}
cetak(alir_helper());
EOF

check_reject reserved-var-alir-prefix "reserved" <<'EOF'
state alir_argc: int = 3;
cetak(alir_argc);
EOF

check_reject reserved-var-libc "reserved" <<'EOF'
state malloc: int = 3;
cetak(malloc);
EOF

check_reject reserved-param-libc "reserved" <<'EOF'
fungsi f(exit: int) -> int {
    kembali exit;
}
cetak(f(1));
EOF

# Near-misses must stay legal: "alirx" is not the "alir_" prefix.
check_case reserved-near-miss-ok 0 "5" "" <<'EOF'
state alirx: int = 5;
cetak(alirx);
EOF

# User identifiers that collide with C math/libc builtins (log, sin, exp,
# pow) must still compile and run; both compilers prefix user identifiers
# with u_ in generated C, including array names used in sizeof().
check_case user-prefix-c-collision 0 $'ABC\nC6\n-1' "" <<'EOF'
state log: int[3] = {65, 66, 67};
fungsi sin(exp: int) -> int {
    state pow: int = exp + 2;
    kembali pow;
}
state s: teks = teks_dari_arr(log, 0, 3);
cetak_teks(s);
tulis_arr(log, 2, 1);
cetak(sin(4));
cetak(baca_file("no-such-file-alir", log, 3));
bebas_teks(s);
EOF

# --- null teks safety ---
check_case null-teks-cetak 1 "" "alir: cetak_teks on null text (baris 2)" <<'EOF'
state s: teks;
cetak_teks(s);
EOF

check_case null-teks-tulis 1 "" "alir: tulis_teks on null text (baris 3)" <<'EOF'
fungsi f() -> int {
    state s: teks;
    tulis_teks(s);
    kembali 0;
}
cetak(f());
EOF

check_case null-teks-galat 1 "" "alir: tulis_galat on null text (baris 5)" <<'EOF'
struktur Box {
    nama: teks;
}
state b: Box;
tulis_galat(b.nama);
EOF

check_case null-teks-panjang 1 "" "alir: panjang on null text (baris 2)" <<'EOF'
state s: teks;
cetak(panjang(s));
EOF

check_case null-teks-baca-file 0 "-1" "" <<'EOF'
state s: teks;
state buf: int[8];
cetak(baca_file(s, buf, 8));
EOF

# --- bebas_teks hardening ---
check_reject bebas-teks-literal "bebas_teks needs a text variable" <<'EOF'
bebas_teks("halo");
EOF

check_reject bebas-teks-call-result "bebas_teks needs a text variable" <<'EOF'
bebas_teks(teks_salin("halo"));
EOF

check_case bebas-teks-double-free 1 "" "alir: bebas_teks on null text (baris 3)" <<'EOF'
state a: teks = teks_salin("halo");
bebas_teks(a);
bebas_teks(a);
EOF

check_case bebas-teks-use-after-free 1 "" "alir: cetak_teks on null text (baris 3)" <<'EOF'
state a: teks = teks_salin("halo");
bebas_teks(a);
cetak_teks(a);
EOF

check_case bebas-teks-alias-use-after-free 1 "" "alir: cetak_teks on freed text (baris 5)" <<'EOF'
state a: teks = teks_salin("halo");
state b: teks;
b = a;
bebas_teks(a);
cetak_teks(b);
EOF

check_case bebas-teks-alias-double-free 1 "" "alir: bebas_teks on freed text (baris 5)" <<'EOF'
state a: teks = teks_salin("halo");
state b: teks;
b = a;
bebas_teks(a);
bebas_teks(b);
EOF

check_case bebas-teks-nonheap 1 "" "alir: bebas_teks on non-heap text (baris 2)" <<'EOF'
state a: teks = "halo";
bebas_teks(a);
EOF

check_case bebas-teks-baca-file-freed 1 "" "alir: baca_file on freed text (baris 6)" <<'EOF'
state a: teks = teks_salin("halo");
state b: teks;
state buf: int[8];
b = a;
bebas_teks(a);
cetak(baca_file(b, buf, 8));
EOF

check_case heap-teks-panjang-byte 0 $'4\n10\n0\n104\n3\n67' "" <<'EOF'
state a: teks = teks_salin("halo");
state b: teks = teks_gabung(a, " dunia");
state c: teks = alokasi_teks(4);
state arr: int[3];
state d: teks;
arr[0] = 65;
arr[1] = 66;
arr[2] = 67;
d = teks_dari_arr(arr, 0, 3);
cetak(panjang(a));
cetak(panjang(b));
cetak(panjang(c));
cetak(byte_teks(b, 0));
cetak(panjang(d));
cetak(byte_teks(d, 2));
bebas_teks(a);
bebas_teks(b);
bebas_teks(c);
bebas_teks(d);
EOF

check_case heap-byte-teks-oob 1 "" "alir: byte_teks out of range (baris 2)" <<'EOF'
state a: teks = teks_salin("A");
cetak(byte_teks(a, 1));
EOF

check_case heap-panjang-freed 1 "" "alir: panjang on freed text (baris 5)" <<'EOF'
state a: teks = teks_salin("halo");
state b: teks;
b = a;
bebas_teks(a);
cetak(panjang(b));
EOF

# ABA known boundary (non-sanitizer): the normal allocator reuses the freed
# block address, so the dangling alias b resolves to the new text allocation.
check_case teks-aba-alias-after-reuse 0 $'66\n4\nBBBB' "" <<'EOF'
state a: teks = teks_salin("AAAA");
state b: teks;
b = a;
bebas_teks(a);
a = teks_salin("BBBB");
cetak(byte_teks(b, 0));
cetak(panjang(b));
cetak_teks(b);
bebas_teks(a);
EOF

check_case bebas-teks-reassign 0 "halo lagi" "" <<'EOF'
state a: teks = teks_salin("halo");
bebas_teks(a);
a = teks_salin("halo lagi");
cetak_teks(a);
bebas_teks(a);
EOF

check_case teks-dari-arr-nul-safety 0 $'3\n0\n0\n-1' "" <<'EOF'
state arr: int[3] = {65, 0, 66};
state t: teks = teks_dari_arr(arr, 0, 3);
cetak(panjang(t));
jika (teks_eq(t, "A")) {
    cetak(1);
} selain {
    cetak(0);
}
jika (t == "A") {
    cetak(1);
} selain {
    cetak(0);
}
cetak(baca_file(t, arr, 3));
bebas_teks(t);
EOF

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count builtin/reserved-name runs failed"
    exit 1
fi
echo "all $count builtin/reserved-name runs passed"
