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

check_reject() {
    name="$1"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in alir-compiler stage0; do
        count=$((count + 1))
        set +e
        if [ "$compiler" = stage0 ]; then
            "$here/stage0" "$src" "$tmp/$name.$compiler.c" \
                2>"$tmp/$name.$compiler.err"
        else
            "$here/alir-compiler" "$src" >"$tmp/$name.$compiler.c" \
                2>"$tmp/$name.$compiler.err"
        fi
        actual=$?
        set -e
        if [ "$actual" -eq 0 ]; then
            echo "FAIL $name/$compiler: out-of-range constant accepted"
            failures=$((failures + 1))
        elif ! grep -q "out of range" "$tmp/$name.$compiler.err"; then
            echo "FAIL $name/$compiler: wrong error"
            cat "$tmp/$name.$compiler.err"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_case oob-runtime 1 "" "alir: index out of range (baris 3)" <<'EOF'
state buf: int[4];
state i: int = 4;
buf[i] = 7;
cetak(buf[i]);
EOF

check_case oob-runtime-struct 1 "" "alir: index out of range (baris 6)" <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
state i: int = 2;
ps[i].x = 7;
cetak(ps[i].x);
EOF

check_reject oob-constant-struct <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
ps[2].x = 7;
EOF

check_reject oob-constant-struct-read <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
cetak(ps[2].x);
EOF

check_reject oob-constant <<'EOF'
state buf: int[4];
buf[4] = 7;
EOF

check_reject oob-constant-read <<'EOF'
state buf: int[4];
cetak(buf[4]);
EOF

check_reject oob-negative-literal <<'EOF'
state buf: int[4];
buf[-1] = 7;
EOF

check_reject oob-constant-expr <<'EOF'
state buf: int[4];
buf[2 + 3] = 7;
EOF

check_reject oob-constant-expr-precedence <<'EOF'
state buf: int[4];
cetak(buf[1 + 2 * 2]);
EOF

check_reject oob-literal-above-fold-cap <<'EOF'
state buf: int[4];
buf[1000000001] = 7;
EOF

check_reject oob-negative-literal-above-fold-cap <<'EOF'
state buf: int[4];
buf[-1000000001] = 7;
EOF

check_reject oob-int64-max-literal <<'EOF'
state buf: int[4];
buf[9223372036854775807] = 7;
EOF

check_reject oob-int64-min-literal <<'EOF'
state buf: int[4];
buf[-9223372036854775808] = 7;
EOF

check_case valid-constant-expr 0 $'7' "" <<'EOF'
state buf: int[8];
buf[2 + 3] = 7;
cetak(buf[5]);
EOF

check_case valid-large-arithmetic-index 0 $'7' "" <<'EOF'
state buf: int[4];
buf[1000000001 - 1000000001] = 7;
cetak(buf[0]);
EOF

count=$((count + 1))
printf 'state x: int;\nx = ;\n' > "$tmp/line-number.flow"
if "$here/alir-compiler" "$tmp/line-number.flow" >/dev/null \
    2>"$tmp/line-number.err"; then
    echo "FAIL line-number/alir-compiler: invalid program accepted"
    failures=$((failures + 1))
elif grep -q "^compiler: line 2: " "$tmp/line-number.err"; then
    echo "PASS line-number/alir-compiler"
else
    echo "FAIL line-number/alir-compiler: missing line number"
    cat "$tmp/line-number.err"
    failures=$((failures + 1))
fi

check_case valid-literal-bounds 0 $'7\n7' "" <<'EOF'
state buf: int[4];
buf[0] = 7;
buf[3] = 7;
cetak(buf[0]);
cetak(buf[3]);
EOF

check_case oob-negative 1 "" "alir: index out of range (baris 3)" <<'EOF'
state buf: int[4];
state i: int = 0 - 1;
cetak(buf[i]);
EOF

check_case byte-teks-oob 1 "" "alir: byte_teks out of range (baris 1)" <<'EOF'
cetak(byte_teks("A", 5));
EOF

check_case byte-teks-equal-length-oob 1 "" "alir: byte_teks out of range (baris 1)" <<'EOF'
cetak(byte_teks("A", 1));
EOF

check_case tulis-arr-oob 1 "" "alir: tulis_arr out of range (baris 2)" <<'EOF'
state buf: int[4];
tulis_arr(buf, 2, 4);
EOF

check_case baca-file-capacity 0 "-1" "" <<'EOF'
state buf: int[4];
state n: int = baca_file("x", buf, 100);
cetak(n);
EOF

check_case baca-file-read-error 0 "-1" "" <<'EOF'
state buf: int[4];
state n: int = baca_file(".", buf, 4);
cetak(n);
EOF

check_case valid-shadowed-arrays 0 $'1\n2' "" <<'EOF'
state buf: int[4];
buf[3] = 1;
fungsi f() -> int {
    state buf: int[8];
    buf[7] = 2;
    kembali buf[7];
}
cetak(buf[3]);
cetak(f());
EOF

check_case valid-in-bounds 0 $'0\n3\n6\n9\n66' "" <<'EOF'
state buf: int[4];
state i: int = 0;
selama (i < 4) {
    buf[i] = i * 3;
    i = i + 1;
}
state j: int = 0;
selama (j < 4) {
    cetak(buf[j]);
    j = j + 1;
}
cetak(byte_teks("ABC", 1));
EOF

check_case range-loop-sum 0 $'6' "" <<'EOF'
state buf: int[4];
state i: int = 0;
state total: int = 0;
selama (i < 4) {
    buf[i] = i;
    total = total + buf[i];
    i = i + 1;
}
cetak(total);
EOF

check_case range-loop-le 0 $'6' "" <<'EOF'
state buf: int[4];
state i: int = 0;
state total: int = 0;
selama (i <= 3) {
    buf[i] = i;
    total = total + buf[i];
    i = i + 1;
}
cetak(total);
EOF

check_case range-loop-bound-var 0 $'6' "" <<'EOF'
state buf: int[4];
state i: int = 0;
state n: int = 4;
state total: int = 0;
selama (i < n) {
    buf[i] = i;
    total = total + buf[i];
    i = i + 1;
}
cetak(total);
EOF

check_case range-loop-start-offset 0 $'5' "" <<'EOF'
state buf: int[4];
state i: int = 2;
state total: int = 0;
selama (i < 4) {
    buf[i] = i;
    total = total + buf[i];
    i = i + 1;
}
cetak(total);
EOF

check_case range-loop-assign-invalidates 1 "" "alir: index out of range (baris 5)" <<'EOF'
state buf: int[4];
state i: int = 0;
selama (i < 4) {
    i = i + 1;
    buf[i] = 1;
}
EOF

check_case range-loop-bound-change 1 "" "alir: index out of range (baris 8)" <<'EOF'
state buf: int[4];
state i: int = 0;
state n: int = 4;
selama (i < n) {
    jika (i == 0) {
        n = 10;
    }
    buf[i] = i;
    i = i + 1;
}
EOF

check_case range-loop-call-invalidates 1 "" "alir: index out of range (baris 9)" <<'EOF'
state buf: int[4];
state i: int = 0;
fungsi naik() -> int {
    i = i + 5;
    kembali 0;
}
selama (i < 4) {
    naik();
    buf[i] = 1;
    i = i + 1;
}
EOF

check_case range-expr-offset 0 $'10' "" <<'EOF'
state buf: int[5];
state i: int = 0;
state total: int = 0;
selama (i < 4) {
    buf[i + 1] = i + 1;
    total = total + buf[i + 1];
    i = i + 1;
}
cetak(total);
EOF

check_case range-expr-scale 0 $'6' "" <<'EOF'
state buf: int[8];
state i: int = 0;
state total: int = 0;
selama (i < 4) {
    buf[i * 2] = i;
    total = total + buf[i * 2];
    i = i + 1;
}
cetak(total);
EOF

check_case range-expr-mod 0 $'10' "" <<'EOF'
state buf: int[3];
state i: int = 0;
state total: int = 0;
selama (i < 5) {
    buf[i % 3] = i;
    total = total + buf[i % 3];
    i = i + 1;
}
cetak(total);
EOF

check_case range-expr-div 0 $'6' "" <<'EOF'
state buf: int[2];
state i: int = 0;
state total: int = 0;
selama (i < 4) {
    buf[i / 2] = i;
    total = total + buf[i / 2];
    i = i + 1;
}
cetak(total);
EOF

check_case range-expr-keep 1 "" "alir: index out of range (baris 4)" <<'EOF'
state buf: int[4];
state i: int = 0;
selama (i < 4) {
    buf[i + 1] = i;
    i = i + 1;
}
EOF

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count M4 runs failed"
    exit 1
fi
echo "all $count M4 runs passed"
