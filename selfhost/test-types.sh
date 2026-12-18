#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

if [ -f "$here/stage0.c" ] && [ -x "$here/stage0" ]; then
    "$here/build.sh" >/dev/null
    compilers="alir-compiler stage0"
else
    "$here/standalone.sh" >/dev/null
    compilers="build/alir-standalone"
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

failures=0
count=0

run_compiler() {
    compiler="$1"
    src="$2"
    out="$3"
    err="$4"
    if [ "$compiler" = stage0 ]; then
        "$here/stage0" "$src" "$out" 2>"$err"
    else
        "$here/$compiler" "$src" >"$out" 2>"$err"
    fi
}

run_compiler_fast() {
    compiler="$1"
    src="$2"
    out="$3"
    err="$4"
    if [ "$compiler" = stage0 ]; then
        "$here/stage0" --fast "$src" "$out" 2>"$err"
    else
        "$here/$compiler" --fast "$src" >"$out" 2>"$err"
    fi
}

check_fast() {
    name="$1"
    expected="$2"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        if ! run_compiler_fast "$compiler" "$src" "$tmp/$name.$tag.c" \
            "$tmp/$name.$tag.cerr"; then
            echo "FAIL $name/$compiler: rejected"
            cat "$tmp/$name.$tag.cerr"
            failures=$((failures + 1))
            continue
        fi
        if grep -q 'alir_idx((int64_t)' "$tmp/$name.$tag.c" ||
            grep 'alir_addsub(' "$tmp/$name.$tag.c" | grep -qv 'static inline' ||
            grep 'alir_muldivmod(' "$tmp/$name.$tag.c" | grep -qv 'static inline' ||
            grep 'alir_neg(' "$tmp/$name.$tag.c" | grep -qv 'static inline'; then
            echo "FAIL $name/$compiler: fast mode still emits runtime checks"
            failures=$((failures + 1))
            continue
        fi
        if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
            "$tmp/$name.$tag.c" -o "$tmp/$name.$tag" \
            >/dev/null 2>"$tmp/$name.$tag.gcc"; then
            echo "FAIL $name/$compiler: gcc rejected output"
            failures=$((failures + 1))
            continue
        fi
        actual="$("$tmp/$name.$tag")"
        if [ "$actual" != "$expected" ]; then
            echo "FAIL $name/$compiler: got [$actual] want [$expected]"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_accept() {
    name="$1"
    expected="$2"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        if ! run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" \
            "$tmp/$name.$tag.cerr"; then
            echo "FAIL $name/$compiler: rejected"
            cat "$tmp/$name.$tag.cerr"
            failures=$((failures + 1))
            continue
        fi
        if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
            "$tmp/$name.$tag.c" -o "$tmp/$name.$tag" \
            >/dev/null 2>"$tmp/$name.$tag.gcc"; then
            echo "FAIL $name/$compiler: gcc rejected output"
            failures=$((failures + 1))
            continue
        fi
        actual="$("$tmp/$name.$tag")"
        if [ "$actual" != "$expected" ]; then
            echo "FAIL $name/$compiler: got [$actual] want [$expected]"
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
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        set +e
        run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" \
            "$tmp/$name.$tag.err"
        actual=$?
        set -e
        if [ "$actual" -eq 0 ]; then
            echo "FAIL $name/$compiler: invalid program accepted"
            failures=$((failures + 1))
        elif ! grep -Eqi "type|expect|array|unknown|declared|teks|bool|number|parameter|argument|operand|initializer|syntax|struct|field|enum|variant|target" \
            "$tmp/$name.$tag.err"; then
            echo "FAIL $name/$compiler: unclear error"
            cat "$tmp/$name.$tag.err"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

deep="$tmp/nested-expression.flow"
{
    printf 'cetak('
    printf '%0.s(' {1..300}
    printf '1'
    printf '%0.s)' {1..300}
    printf ');\n'
} > "$deep"
for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    set +e
    run_compiler "$compiler" "$deep" "$tmp/deep.$tag.c" "$tmp/deep.$tag.err"
    actual=$?
    set -e
    if [ "$actual" -eq 0 ]; then
        echo "FAIL nested-expression/$compiler: accepted"
        failures=$((failures + 1))
    elif ! grep -qi "deeply nested" "$tmp/deep.$tag.err"; then
        echo "FAIL nested-expression/$compiler: unclear error"
        cat "$tmp/deep.$tag.err"
        failures=$((failures + 1))
    else
        echo "PASS nested-expression/$compiler"
    fi
done

deepinit="$tmp/nested-initializer.flow"
{
    printf 'state x: int = '
    awk 'BEGIN { for (i = 0; i < 200000; i++) printf "{"; printf "1"; for (i = 0; i < 200000; i++) printf "}"; printf ";\n" }'
} > "$deepinit"
for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    set +e
    run_compiler "$compiler" "$deepinit" "$tmp/deepinit.$tag.c" "$tmp/deepinit.$tag.err"
    actual=$?
    set -e
    if [ "$actual" -eq 0 ]; then
        echo "FAIL nested-initializer/$compiler: accepted"
        failures=$((failures + 1))
    elif [ "$actual" -gt 128 ]; then
        echo "FAIL nested-initializer/$compiler: crashed (exit $actual)"
        failures=$((failures + 1))
    elif [ ! -s "$tmp/deepinit.$tag.err" ]; then
        echo "FAIL nested-initializer/$compiler: no diagnostic"
        failures=$((failures + 1))
    elif [ "$compiler" = stage0 ] && ! grep -qi "deeply nested" "$tmp/deepinit.$tag.err"; then
        echo "FAIL nested-initializer/$compiler: expected depth-limit error"
        cat "$tmp/deepinit.$tag.err"
        failures=$((failures + 1))
    else
        echo "PASS nested-initializer/$compiler"
    fi
done

check_accept text-literal $'Alir\n4' <<'EOF'
state s: teks = "Alir";
cetak_teks(s);
cetak(panjang(s));
EOF

check_accept text-param-return "ok" <<'EOF'
fungsi echo(s: teks) -> teks {
    kembali s;
}
state t: teks = echo("ok");
cetak_teks(t);
EOF

check_accept text-equality $'1\n2' <<'EOF'
state a: teks = "sama";
state b: teks = "sama";
state c: teks = "beda";
jika (teks_eq(a, b)) {
    cetak(1);
} selain {
    cetak(0);
}
jika (teks_eq(a, c)) {
    cetak(0);
} selain {
    cetak(2);
}
EOF

check_accept text-equality-operator $'1\n2\n3\n4' <<'EOF'
state a: teks = "sama";
state b: teks = "sama";
state c: teks = "beda";
jika (a == b) {
    cetak(1);
} selain {
    cetak(0);
}
jika (a != b) {
    cetak(9);
} selain {
    cetak(2);
}
jika (a == c) {
    cetak(8);
} selain {
    cetak(3);
}
jika (a != c) {
    cetak(4);
} selain {
    cetak(7);
}
EOF

check_reject text-equality-mismatch <<'EOF'
state a: teks = "sama";
state n: int = 1;
jika (a == n) {
    cetak(1);
}
EOF

check_accept v02-integer-first "3" <<'EOF'
1 + 2;
cetak(3);
EOF

check_accept forward-global "7" <<'EOF'
fungsi f() -> int {
    kembali x;
}
state x: int = 7;
cetak(f());
EOF

check_accept forward-global-array "9" <<'EOF'
fungsi ambil() -> int {
    kembali a[0];
}
state a: int[3];
a[0] = 9;
cetak(ambil());
EOF

check_reject text-equality-second-int <<'EOF'
state a: teks = "sama";
state ok: bool = teks_eq(a, 1);
EOF

check_reject text-equality-first-int <<'EOF'
state ok: bool = teks_eq(1, "sama");
EOF

check_reject text-equality-to-int <<'EOF'
state a: teks = "sama";
state ok: int = teks_eq(a, a);
EOF

check_reject text-equality-arity <<'EOF'
state a: teks = "sama";
state ok: bool = teks_eq(a);
EOF

check_accept text-default-int $'5' <<'EOF'
fungsi inc(x: int) -> int {
    kembali x + 1;
}
cetak(inc(4));
EOF

check_accept array-bytes "A" <<'EOF'
state b: int[3];
b[0] = 65;
tulis_arr(b, 0, 1);
EOF

check_accept baca-file-missing "-1" <<'EOF'
state b: int[4];
cetak(baca_file("no-such-file", b, 4));
EOF

check_accept shadow-scope $'a\n1' <<'EOF'
state x: int = 1;
jika (1) {
    state x: teks = "a";
    cetak_teks(x);
}
cetak(x);
EOF

check_reject int-from-text <<'EOF'
state x: int = "hi";
EOF

check_reject text-from-int <<'EOF'
state s: teks = 1;
EOF

check_reject write-text-int <<'EOF'
tulis_teks(1);
EOF

check_reject print-text-int <<'EOF'
cetak("hi");
EOF

check_reject text-arithmetic <<'EOF'
state s: teks = "hi";
cetak(s + 1);
EOF

check_reject arg-type <<'EOF'
fungsi f(a: teks) -> int {
    kembali panjang(a);
}
cetak(f(1));
EOF

check_reject too-many-args <<'EOF'
fungsi f(a: int) -> int {
    kembali a;
}
cetak(f(1, 2));
EOF

check_reject too-few-args <<'EOF'
fungsi f(a: int, b: int) -> int {
    kembali a + b;
}
cetak(f(1));
EOF

check_reject return-type <<'EOF'
fungsi f() -> teks {
    kembali 1;
}
EOF

check_reject assign-type <<'EOF'
state a: int;
state s: teks = "hi";
a = s;
EOF

check_reject array-as-value <<'EOF'
state b: int[2];
cetak(b);
EOF

check_reject assign-array <<'EOF'
state b: int[2];
b = 1;
EOF

check_reject tulis-arr-int <<'EOF'
tulis_arr(1, 0, 1);
EOF

check_reject array-element-text <<'EOF'
state s: teks = "hi";
state b: int[2];
b[0] = s;
EOF

check_reject text-array <<'EOF'
state s: teks[2];
EOF

check_reject duplicate-local <<'EOF'
fungsi f() -> int {
    state a: int;
    state a: int;
    kembali a;
}
EOF

check_reject duplicate-global <<'EOF'
state a: int;
state a: int;
EOF

check_reject duplicate-function <<'EOF'
fungsi f() -> int {
    kembali 0;
}
fungsi f() -> int {
    kembali 1;
}
EOF

check_reject unknown-variable <<'EOF'
cetak(nope);
EOF

check_reject unknown-function <<'EOF'
cetak(nope(1));
EOF

check_reject index-non-array <<'EOF'
state x: int = 1;
cetak(x[0]);
EOF

check_reject index-text <<'EOF'
state b: int[2];
state s: teks = "hi";
cetak(b[s]);
EOF

check_reject const-index-paren-out-of-range <<'EOF'
state buf: int[4];
cetak(buf[(2 + 3)]);
EOF

check_accept const-index-paren-in-range 7 <<'EOF'
state buf: int[4];
buf[(2 + 1)] = 7;
cetak(buf[(1 + 2)]);
EOF

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/range-elide.flow" <<'EOF'
state buf: int[4];
state i: int = 0;
selama (i < 4) {
    buf[i] = i;
    i = i + 1;
}
EOF
    if ! run_compiler "$compiler" "$tmp/range-elide.flow" \
        "$tmp/range-elide.$tag.c" "$tmp/range-elide.$tag.err"; then
        echo "FAIL range-elide/$compiler: rejected"
        failures=$((failures + 1))
    elif grep -q "\[alir_idx(" "$tmp/range-elide.$tag.c"; then
        echo "FAIL range-elide/$compiler: bounds check not elided"
        failures=$((failures + 1))
    else
        echo "PASS range-elide/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/range-keep.flow" <<'EOF'
state buf: int[4];
state i: int = 0;
selama (i < 5) {
    buf[i] = i;
    i = i + 1;
}
EOF
    if ! run_compiler "$compiler" "$tmp/range-keep.flow" \
        "$tmp/range-keep.$tag.c" "$tmp/range-keep.$tag.err"; then
        echo "FAIL range-keep/$compiler: rejected"
        failures=$((failures + 1))
    elif ! grep -q "\[alir_idx(" "$tmp/range-keep.$tag.c"; then
        echo "FAIL range-keep/$compiler: out-of-range loop elided"
        failures=$((failures + 1))
    else
        echo "PASS range-keep/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/range-expr-elide.flow" <<'EOF'
state buf: int[5];
state wide: int[8];
state i: int = 0;
selama (i < 4) {
    buf[i + 1] = i;
    wide[i * 2] = i % 2;
    buf[i] = wide[i * 2];
    i = i + 1;
}
EOF
    if ! run_compiler "$compiler" "$tmp/range-expr-elide.flow" \
        "$tmp/range-expr-elide.$tag.c" "$tmp/range-expr-elide.$tag.err"; then
        echo "FAIL range-expr-elide/$compiler: rejected"
        failures=$((failures + 1))
    elif grep -q "\[alir_idx(" "$tmp/range-expr-elide.$tag.c"; then
        echo "FAIL range-expr-elide/$compiler: bounds check not elided"
        failures=$((failures + 1))
    else
        echo "PASS range-expr-elide/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/range-expr-keep.flow" <<'EOF'
state buf: int[4];
state i: int = 0;
selama (i < 4) {
    buf[i + 1] = i;
    i = i + 1;
}
EOF
    if ! run_compiler "$compiler" "$tmp/range-expr-keep.flow" \
        "$tmp/range-expr-keep.$tag.c" "$tmp/range-expr-keep.$tag.err"; then
        echo "FAIL range-expr-keep/$compiler: rejected"
        failures=$((failures + 1))
    elif ! grep -q "\[alir_idx(" "$tmp/range-expr-keep.$tag.c"; then
        echo "FAIL range-expr-keep/$compiler: out-of-range expr elided"
        failures=$((failures + 1))
    else
        echo "PASS range-expr-keep/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/range-desc-elide.flow" <<'EOF'
state buf: int[4];
state i: int = 3;
selama (i >= 0) {
    buf[i] = i;
    i = i - 1;
}
EOF
    if ! run_compiler "$compiler" "$tmp/range-desc-elide.flow" \
        "$tmp/range-desc-elide.$tag.c" "$tmp/range-desc-elide.$tag.err"; then
        echo "FAIL range-desc-elide/$compiler: rejected"
        failures=$((failures + 1))
    elif grep -q "\[alir_idx(" "$tmp/range-desc-elide.$tag.c"; then
        echo "FAIL range-desc-elide/$compiler: bounds check not elided"
        failures=$((failures + 1))
    else
        echo "PASS range-desc-elide/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/range-desc-keep.flow" <<'EOF'
state buf: int[4];
state i: int = 4;
selama (i >= 0) {
    buf[i] = i;
    i = i - 1;
}
EOF
    if ! run_compiler "$compiler" "$tmp/range-desc-keep.flow" \
        "$tmp/range-desc-keep.$tag.c" "$tmp/range-desc-keep.$tag.err"; then
        echo "FAIL range-desc-keep/$compiler: rejected"
        failures=$((failures + 1))
    elif ! grep -q "\[alir_idx(" "$tmp/range-desc-keep.$tag.c"; then
        echo "FAIL range-desc-keep/$compiler: out-of-range descending loop elided"
        failures=$((failures + 1))
    else
        echo "PASS range-desc-keep/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/counter-asc-elide.flow" <<'EOF'
state buf: int[4];
state i: int = 0;
selama (i < 4) {
    buf[i] = 7;
    i = i + 1;
}
cetak(buf[0]);
cetak(buf[3]);
EOF
    if ! run_compiler "$compiler" "$tmp/counter-asc-elide.flow" \
        "$tmp/counter-asc-elide.$tag.c" "$tmp/counter-asc-elide.$tag.err"; then
        echo "FAIL counter-asc-elide/$compiler: rejected"
        failures=$((failures + 1))
    elif [ "$(grep 'alir_addsub(' "$tmp/counter-asc-elide.$tag.c" | grep -v 'static inline' | wc -l)" -ne 0 ]; then
        echo "FAIL counter-asc-elide/$compiler: counter update still checked"
        failures=$((failures + 1))
    elif ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
        "$tmp/counter-asc-elide.$tag.c" -o "$tmp/counter-asc-elide.$tag" 2>/dev/null; then
        echo "FAIL counter-asc-elide/$compiler: gcc rejected output"
        failures=$((failures + 1))
    elif [ "$("$tmp/counter-asc-elide.$tag")" != $'7\n7' ]; then
        echo "FAIL counter-asc-elide/$compiler: wrong output"
        failures=$((failures + 1))
    else
        echo "PASS counter-asc-elide/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/counter-desc-elide.flow" <<'EOF'
state buf: int[4];
state i: int = 3;
selama (i >= 0) {
    buf[i] = 7;
    i = i - 1;
}
cetak(buf[0]);
cetak(buf[3]);
EOF
    if ! run_compiler "$compiler" "$tmp/counter-desc-elide.flow" \
        "$tmp/counter-desc-elide.$tag.c" "$tmp/counter-desc-elide.$tag.err"; then
        echo "FAIL counter-desc-elide/$compiler: rejected"
        failures=$((failures + 1))
    elif [ "$(grep 'alir_addsub(' "$tmp/counter-desc-elide.$tag.c" | grep -v 'static inline' | wc -l)" -ne 0 ]; then
        echo "FAIL counter-desc-elide/$compiler: counter update still checked"
        failures=$((failures + 1))
    elif ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
        "$tmp/counter-desc-elide.$tag.c" -o "$tmp/counter-desc-elide.$tag" 2>/dev/null; then
        echo "FAIL counter-desc-elide/$compiler: gcc rejected output"
        failures=$((failures + 1))
    elif [ "$("$tmp/counter-desc-elide.$tag")" != $'7\n7' ]; then
        echo "FAIL counter-desc-elide/$compiler: wrong output"
        failures=$((failures + 1))
    else
        echo "PASS counter-desc-elide/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/counter-step2-keep.flow" <<'EOF'
state buf: int[8];
state i: int = 0;
selama (i < 8) {
    buf[i] = 7;
    i = i + 2;
}
cetak(buf[6]);
EOF
    if ! run_compiler "$compiler" "$tmp/counter-step2-keep.flow" \
        "$tmp/counter-step2-keep.$tag.c" "$tmp/counter-step2-keep.$tag.err"; then
        echo "FAIL counter-step2-keep/$compiler: rejected"
        failures=$((failures + 1))
    elif [ "$(grep 'alir_addsub(' "$tmp/counter-step2-keep.$tag.c" | grep -v 'static inline' | wc -l)" -lt 1 ]; then
        echo "FAIL counter-step2-keep/$compiler: non-unit step elided"
        failures=$((failures + 1))
    else
        echo "PASS counter-step2-keep/$compiler"
    fi
done

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    cat > "$tmp/counter-keep-other.flow" <<'EOF'
state buf: int[4];
state i: int = 0;
state j: int = 0;
selama (i < 4) {
    buf[i] = 7;
    j = j + 1;
    i = i + 1;
}
cetak(buf[3]);
cetak(j);
EOF
    if ! run_compiler "$compiler" "$tmp/counter-keep-other.flow" \
        "$tmp/counter-keep-other.$tag.c" "$tmp/counter-keep-other.$tag.err"; then
        echo "FAIL counter-keep-other/$compiler: rejected"
        failures=$((failures + 1))
    elif [ "$(grep 'alir_addsub(' "$tmp/counter-keep-other.$tag.c" | grep -v 'static inline' | wc -l)" -ne 1 ]; then
        echo "FAIL counter-keep-other/$compiler: expected exactly one checked add"
        failures=$((failures + 1))
    else
        echo "PASS counter-keep-other/$compiler"
    fi
done

check_accept bool-logic $'1\n2\n3' <<'EOF'
state b: bool = benar;
jika (b) {
    cetak(1);
}
jika (!salah && 1 < 2) {
    cetak(2);
}
jika (salah || 2 == 2) {
    cetak(3);
}
EOF

check_accept bool-param-return "4" <<'EOF'
fungsi flip(x: bool) -> bool {
    kembali !x;
}
jika (flip(salah)) {
    cetak(4);
}
EOF

check_reject bool-from-int <<'EOF'
state b: bool = 1;
EOF

check_reject int-from-bool <<'EOF'
state x: int = benar;
EOF

check_reject print-bool <<'EOF'
cetak(benar);
EOF

check_reject bool-arithmetic <<'EOF'
state b: bool = benar;
cetak(b + 1);
EOF

check_reject bool-index <<'EOF'
state a: int[2];
state b: bool = benar;
cetak(a[b]);
EOF

check_reject not-int <<'EOF'
jika (!1) {
    cetak(1);
}
EOF

check_reject logical-int <<'EOF'
jika (1 && 2) {
    cetak(1);
}
EOF

check_reject compare-bool <<'EOF'
jika (1 < benar) {
    cetak(1);
}
EOF

check_accept struct-basic $'7\nA\n1\n4\n5' <<'EOF'
struktur Titik {
    x: int;
    y: int;
    nama: teks;
    aktif: bool;
}
state p: Titik;
p.x = 3;
p.y = 4;
p.nama = "A";
p.aktif = benar;
cetak(p.x + p.y);
cetak_teks(p.nama);
jika (p.aktif) {
    cetak(1);
} selain {
    cetak(0);
}
state q: Titik;
q = p;
cetak(q.y);
q.x = 5;
cetak(q.x);
EOF

check_accept struct-local-zero $'9\n2' <<'EOF'
struktur Pasangan {
    a: int;
    b: int;
}
fungsi jumlah() -> int {
    state t: Pasangan;
    t.a = 9;
    kembali t.a + t.b;
}
fungsi salin() -> int {
    state a: Pasangan;
    state b: Pasangan;
    a.a = 2;
    b = a;
    kembali b.a;
}
cetak(jumlah());
cetak(salin());
EOF

check_accept struct-forward-global "6" <<'EOF'
struktur Kotak {
    v: int;
}
fungsi ambil() -> int {
    kembali kotak.v;
}
state kotak: Kotak;
kotak.v = 6;
cetak(ambil());
EOF

check_reject struct-unknown-field <<'EOF'
struktur Titik {
    x: int;
}
state p: Titik;
p.z = 1;
EOF

check_reject struct-field-type <<'EOF'
struktur Titik {
    x: int;
}
state p: Titik;
p.x = "salah";
EOF

check_accept struct-nested $'5\n10\n1\n1\n99' <<'EOF'
struktur Titik {
    x: int;
    y: int;
}
struktur Kotak {
    awal: Titik;
    akhir: Titik;
    nama: teks;
}
fungsi tengah(k: Kotak) -> Titik {
    state t: Titik;
    t.x = (k.awal.x + k.akhir.x) / 2;
    t.y = (k.awal.y + k.akhir.y) / 2;
    kembali t;
}
state k: Kotak;
k.awal.x = 0;
k.awal.y = 0;
k.akhir.x = 10;
k.akhir.y = 20;
k.nama = "kotak";
cetak(tengah(k).x);
cetak(tengah(k).y);
state dalam: Titik;
dalam.x = 1;
dalam.y = 2;
k.awal = dalam;
cetak(k.awal.x);
state salin: Kotak;
salin = k;
salin.awal.x = 99;
cetak(k.awal.x);
cetak(salin.awal.x);
EOF

check_accept struct-nested-local-zero "0" <<'EOF'
struktur Titik {
    x: int;
}
struktur Kotak {
    isi: Titik;
}
fungsi ambil() -> int {
    state k: Kotak;
    kembali k.isi.x;
}
cetak(ambil());
EOF

check_reject struct-recursive <<'EOF'
struktur Node {
    next: Node;
}
EOF

check_reject struct-nested-type <<'EOF'
struktur A {
    x: int;
}
struktur B {
    a: A;
}
state b: B;
state a: A;
a.x = 1;
b.a = 1;
EOF

check_reject struct-nested-field-scalar <<'EOF'
struktur A {
    x: int;
}
struktur B {
    a: A;
}
state b: B;
cetak(b.a.x.y);
EOF

check_reject struct-nested-temp <<'EOF'
struktur A {
    x: int;
}
struktur B {
    a: A;
}
fungsi buat() -> B {
    state b: B;
    kembali b;
}
buat().a.x = 1;
EOF

check_reject enum-field-access <<'EOF'
enum Warna { Merah, Biru }
state w: Warna;
cetak(w.x);
EOF

check_reject enum-return-field <<'EOF'
enum Warna { Merah, Biru }
fungsi ambil() -> Warna {
    kembali Merah;
}
cetak(ambil().x);
EOF

check_reject struct-initializer-scalar <<'EOF'
struktur Titik {
    x: int;
}
state p: Titik = 1;
EOF

check_reject struct-local-initializer-scalar <<'EOF'
struktur Titik {
    x: int;
}
fungsi f() -> int {
    state t: Titik = 1;
    kembali t.x;
}
EOF

check_accept struct-param "7" <<'EOF'
struktur Titik {
    x: int;
}
fungsi f(t: Titik) -> int {
    kembali t.x;
}
state p: Titik;
p.x = 7;
cetak(f(p));
EOF

check_accept struct-return $'3\n8' <<'EOF'
struktur Titik {
    x: int;
    y: int;
}
fungsi f() -> Titik {
    state t: Titik;
    t.x = 3;
    t.y = 8;
    kembali t;
}
state p: Titik;
p = f();
cetak(p.x);
cetak(p.y);
EOF

check_accept struct-param-copy $'99\n4' <<'EOF'
struktur Titik {
    x: int;
}
fungsi ubah(t: Titik) -> int {
    t.x = 99;
    kembali t.x;
}
state p: Titik;
p.x = 4;
cetak(ubah(p));
cetak(p.x);
EOF

check_accept struct-return-fields $'siap\n9\n9' <<'EOF'
struktur Data {
    nama: teks;
    aktif: bool;
    n: int;
}
fungsi buat(nama: teks, n: int) -> Data {
    state d: Data;
    d.nama = nama;
    d.aktif = benar;
    d.n = n;
    kembali d;
}
fungsi pakai(d: Data) -> int {
    jika (d.aktif) {
        cetak_teks(d.nama);
    }
    kembali d.n;
}
state x: Data;
x = buat("siap", 9);
cetak(pakai(x));
cetak(x.n);
EOF

check_reject struct-param-type <<'EOF'
struktur Titik {
    x: int;
}
fungsi f(t: Titik) -> int {
    kembali t.x;
}
cetak(f(1));
EOF

check_reject struct-return-type <<'EOF'
struktur Titik {
    x: int;
}
fungsi f() -> Titik {
    kembali 1;
}
EOF

check_reject struct-return-other <<'EOF'
struktur A {
    x: int;
}
struktur B {
    y: int;
}
fungsi f() -> A {
    state b: B;
    kembali b;
}
EOF

check_reject struct-param-arity <<'EOF'
struktur Titik {
    x: int;
}
fungsi f(t: Titik) -> int {
    kembali t.x;
}
state p: Titik;
cetak(f(p, p));
EOF

check_reject struct-field-assign-call <<'EOF'
struktur Titik {
    x: int;
}
fungsi f() -> Titik {
    state t: Titik;
    kembali t;
}
f().x = 1;
EOF

check_reject struct-cetak <<'EOF'
struktur Titik {
    x: int;
}
state p: Titik;
cetak(p);
EOF

check_accept struct-array $'7\n4\n1' <<'EOF'
struktur Titik {
    x: int;
    y: int;
}
state ps: Titik[2];
ps[0].x = 3;
ps[0].y = 4;
ps[1] = ps[0];
cetak(ps[1].x + ps[1].y);
state q: Titik;
q = ps[1];
q.y = 0;
cetak(ps[1].y);
ps[1].y = ps[1].y - 3;
cetak(ps[1].y);
EOF

check_accept struct-array-local-zero "0" <<'EOF'
struktur Titik {
    x: int;
}
fungsi f() -> int {
    state ps: Titik[3];
    kembali ps[2].x;
}
cetak(f());
EOF

check_reject struct-array-index-type <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
state s: teks = "0";
ps[s].x = 1;
EOF

check_reject struct-array-unknown-field <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
ps[0].z = 1;
EOF

check_reject struct-array-whole-assign <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
state qs: Titik[2];
ps = qs;
EOF

check_reject struct-array-initializer <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2] = 1;
EOF

check_accept struct-initializers $'7\n3\n5\n5\n50\n30\n21' <<'EOF'
struktur Titik {
    x: int;
    y: int;
}
struktur Kotak {
    awal: Titik;
    akhir: Titik;
}
state p: Titik = {3, 4};
cetak(p.x + p.y);
state a: int[4] = {1, 2};
cetak(a[0] + a[1] + a[2] + a[3]);
state q: Titik = {5};
cetak(q.x + q.y);
state k: Kotak = {{1, 2}, {3, 4}};
cetak(k.awal.x + k.akhir.y);
state ps: Titik[3] = {{10, 20}, {30}};
cetak(ps[0].y + ps[1].x + ps[2].x);
state gs: Titik = ps[0];
cetak(gs.x + gs.y);
fungsi lokal() -> int {
    state ls: int[3] = {7, 8};
    state lp: Titik = {1, 2};
    state lps: Titik[2] = {{3, 4}};
    kembali ls[0] + ls[1] + ls[2] + lp.x + lp.y + lps[0].x + lps[1].x;
}
cetak(lokal());
EOF

check_accept struct-initializer-expression "1" <<'EOF'
struktur Titik {
    x: int;
    y: int;
}
state a: Titik = {1, 2};
state b: Titik = a;
cetak(b.x);
EOF

check_accept initializer-local "15" <<'EOF'
struktur Titik {
    x: int;
    y: int;
}
fungsi f() -> int {
    state a: int[3] = {1, 2};
    state p: Titik = {3, 4};
    state ps: Titik[2] = {{5}};
    kembali a[0] + a[1] + a[2] + p.x + p.y + ps[0].x + ps[1].x;
}
cetak(f());
EOF

check_reject int-array-initializer-scalar <<'EOF'
state a: int[3] = 1;
EOF

check_reject int-array-initializer-excess <<'EOF'
state a: int[3] = {1, 2, 3, 4};
EOF

check_reject struct-initializer-excess <<'EOF'
struktur Titik {
    x: int;
}
state p: Titik = {1, 2};
EOF

check_reject struct-initializer-field-type <<'EOF'
struktur Titik {
    x: int;
    y: int;
}
state p: Titik = {1, "x"};
EOF

check_reject scalar-initializer-list <<'EOF'
state x: int = {1};
EOF

check_reject struct-array-initializer-element <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2] = {1, 2};
EOF

check_reject int-array-initializer-nested <<'EOF'
state a: int[2] = {{1}, {2}};
EOF

check_reject struct-array-bytes <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
tulis_arr(ps, 0, 1);
EOF

check_reject struct-array-baca <<'EOF'
struktur Titik {
    x: int;
}
state ps: Titik[2];
cetak(baca_file("x", ps, 1));
EOF

check_reject bool-array <<'EOF'
state b: bool[2];
EOF

check_reject enum-array <<'EOF'
enum Warna {
    merah,
    biru,
}
state w: Warna[2];
EOF

check_reject struct-array-field <<'EOF'
struktur Titik {
    x: int;
}
struktur Papan {
    isi: Titik[2];
}
state p: Papan;
EOF

check_reject struct-access-nonstruct <<'EOF'
state n: int;
cetak(n.x);
EOF

check_reject struct-copy-mismatch <<'EOF'
struktur A {
    x: int;
}
struktur B {
    y: int;
}
state a: A;
state b: B;
b = a;
EOF

check_reject struct-condition <<'EOF'
struktur Titik {
    x: int;
}
state p: Titik;
jika (p) {
    cetak(1);
}
EOF

check_reject struct-duplicate <<'EOF'
struktur Titik {
    x: int;
}
struktur Titik {
    y: int;
}
EOF

check_reject struct-duplicate-field <<'EOF'
struktur Titik {
    x: int;
    x: int;
}
EOF

check_reject struct-unknown-type <<'EOF'
state p: TidakAda;
EOF
check_reject struct-use-before-decl <<'EOF'
fungsi f() -> int {
    state t: Titik;
    kembali t.x;
}
struktur Titik {
    x: int;
}
EOF

check_reject struct-global-before-decl <<'EOF'
state p: Titik;
struktur Titik {
    x: int;
}
EOF

check_reject struct-empty <<'EOF'
struktur Kosong {
}
EOF


check_accept enum-basic $'1\n2\n3\n4\n5' <<'EOF'
enum Warna {
    Merah,
    Hijau,
    Biru,
}
state w: Warna;
w = Biru;
jika (w == Biru) {
    cetak(1);
}
state x: Warna = Merah;
jika (x == Merah) {
    cetak(2);
}
fungsi lawan(w: Warna) -> Warna {
    jika (w == Merah) {
        kembali Biru;
    }
    kembali Merah;
}
state y: Warna = lawan(Merah);
jika (y == Biru) {
    cetak(3);
}
fungsi lokal() -> int {
    state t: Warna;
    t = Hijau;
    jika (t != Merah) {
        kembali 4;
    }
    kembali 0;
}
cetak(lokal());
state z: Warna;
jika (z == Merah) {
    cetak(5);
}
EOF

check_reject enum-unknown-variant <<'EOF'
enum Warna {
    Merah,
    Hijau
}
state w: Warna;
w = Biru;
EOF

check_reject enum-int-assign <<'EOF'
enum Warna {
    Merah
}
state w: Warna;
w = 1;
EOF

check_reject enum-int-init <<'EOF'
enum Warna {
    Merah
}
state n: int = Merah;
EOF

check_reject enum-cetak <<'EOF'
enum Warna {
    Merah
}
state w: Warna;
cetak(w);
EOF

check_reject enum-condition <<'EOF'
enum Warna {
    Merah
}
state w: Warna;
jika (w) {
    cetak(1);
}
EOF

check_reject enum-duplicate-variant <<'EOF'
enum Warna {
    Merah,
    Merah
}
EOF

check_reject enum-duplicate-variant-cross <<'EOF'
enum A {
    X
}
enum B {
    X
}
EOF

check_reject enum-duplicate-type <<'EOF'
enum Warna {
    Merah
}
enum Warna {
    Hijau
}
EOF

check_accept enum-struct-field $'1\n2\n3' <<'EOF'
enum Warna {
    Merah,
    Biru
}
struktur Kotak {
    w: Warna;
    n: int;
}
state k: Kotak = {Biru, 3};
jika (k.w == Biru) {
    cetak(1);
}
k.w = Merah;
jika (k.w == Merah) {
    cetak(2);
}
state q: Kotak = k;
cetak(q.n);
EOF

check_reject enum-field-assign-int <<'EOF'
enum Warna {
    Merah
}
struktur Kotak {
    w: Warna;
}
state k: Kotak;
k.w = 1;
EOF

check_reject enum-field-cetak <<'EOF'
enum Warna {
    Merah
}
struktur Kotak {
    w: Warna;
}
state k: Kotak;
cetak(k.w);
EOF

check_reject enum-different-equality <<'EOF'
enum A {
    X
}
enum B {
    Y
}
state a: A;
state b: B;
jika (a == b) {
    cetak(1);
}
EOF

check_reject enum-int-equality <<'EOF'
enum Warna {
    Merah
}
state w: Warna;
jika (w == 0) {
    cetak(1);
}
EOF

check_reject enum-before-decl <<'EOF'
state w: Warna;
enum Warna {
    Merah
}
EOF

check_reject enum-empty <<'EOF'
enum Kosong {
}
EOF

check_reject enum-array <<'EOF'
enum Warna {
    Merah
}
state ws: Warna[2];
EOF

check_reject enum-arithmetic <<'EOF'
enum Warna {
    Merah
}
state w: Warna;
cetak(w + 1);
EOF

check_reject enum-arg <<'EOF'
enum Warna {
    Merah
}
fungsi f(w: Warna) -> int {
    kembali 1;
}
cetak(f(0));
EOF

check_reject enum-return <<'EOF'
enum Warna {
    Merah
}
fungsi f() -> Warna {
    kembali 0;
}
EOF

check_accept const-condition-fold $'1\n2\n3' <<'EOF'
jika (1) {
    cetak(1);
} selain {
    cetak(9);
}
jika (0) {
    cetak(9);
} selain {
    cetak(2);
}
jika (2 - 2) {
    cetak(9);
} selain jika (1) {
    cetak(3);
}
EOF

check_reject const-condition-still-checks <<'EOF'
jika (0) {
    cetak("teks");
}
EOF

check_fast fast-arith-index $'20\n0\n-5' <<'EOF'
state buf: int[5];
state i: int;
state total: int;
i = 0;
total = 0;
selama (i < 5) {
    buf[i] = i * 2 + 1;
    total = total + buf[i] - 1;
    i = i + 1;
}
cetak(total);
cetak(buf[4] % 3);
cetak(-(buf[2]));
EOF

check_fast fast-index-expression $'5\n2' <<'EOF'
state w: int[10];
state k: int;
k = 1;
selama (k < 3) {
    w[k * 3] = k + 1;
    k = k + 1;
}
cetak(w[3] + w[6]);
cetak(w[9 / 3]);
EOF

check_accept local-zero-init $'0\n0\n1\n0\n0' <<'EOF'
enum Warna {
    Merah,
    Hijau
}
fungsi f() -> int {
    state x: int;
    state b: bool;
    state w: Warna;
    state a: int[3];
    cetak(x);
    jika (b) {
        cetak(1);
    } selain {
        cetak(0);
    }
    jika (w == Merah) {
        cetak(1);
    } selain {
        cetak(0);
    }
    cetak(a[0] + a[2]);
    kembali x;
}
cetak(f());
EOF

check_accept iv-limit-large-var $'42' <<'EOF'
state a: int[4];
state x: int = 5000000000;
state y: int = -9223372036854775807 - 1;
jika (x < 0) {
    cetak(a[x * x]);
    cetak(a[-y]);
}
cetak(42);
EOF

check_reject zero-array-global <<'EOF'
state a: int[0];
EOF

check_reject zero-array-local <<'EOF'
fungsi f() -> int {
    state a: int[0];
    kembali 0;
}
cetak(f());
EOF

check_reject chained-relational <<'EOF'
jika (5 < 3 < 2) {
    cetak(1);
}
EOF

check_reject global-var-func-collision <<'EOF'
state f: int = 1;
fungsi f() -> int {
    kembali 2;
}
cetak(f);
EOF

count=$((count + 1))
many="$tmp/many-tokens.flow"
set +e
yes '1;' | head -n 300000 > "$many"
set -e
limit_compiler="$here/alir-compiler"
if [ ! -x "$limit_compiler" ]; then
    limit_compiler="$here/build/alir-standalone"
fi
set +e
"$limit_compiler" "$many" > "$tmp/many.c" 2> "$tmp/many.err"
many_exit=$?
set -e
if [ "$many_exit" -eq 0 ]; then
    echo "FAIL token-limit: oversized input accepted"
    failures=$((failures + 1))
elif ! grep -q "too many tokens" "$tmp/many.err"; then
    echo "FAIL token-limit: unclear error [$(cat "$tmp/many.err")]"
    failures=$((failures + 1))
else
    echo "PASS token-limit"
fi

count=$((count + 1))
many_arr="$tmp/many-arrays.flow"
awk 'BEGIN { for (i = 0; i < 260; i++) printf "state a%d: int[1];\n", i }' > "$many_arr"
set +e
"$limit_compiler" "$many_arr" > "$tmp/many-arr.c" 2> "$tmp/many-arr.err"
many_arr_exit=$?
set -e
if [ "$many_arr_exit" -eq 0 ]; then
    echo "FAIL array-limit: >256 arrays accepted"
    failures=$((failures + 1))
elif ! grep -q "too many arrays" "$tmp/many-arr.err"; then
    echo "FAIL array-limit: unclear error [$(cat "$tmp/many-arr.err")]"
    failures=$((failures + 1))
else
    echo "PASS array-limit"
fi

for compiler in $compilers; do
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    nul_src="$tmp/nul-$tag.flow"
    printf 'state x: int = 1;\0\ncetak(x);\n' > "$nul_src"
    set +e
    run_compiler "$compiler" "$nul_src" "$tmp/nul-$tag.c" "$tmp/nul-$tag.err"
    nul_exit=$?
    set -e
    if [ "$nul_exit" -eq 0 ]; then
        echo "FAIL nul-byte-input/$compiler: NUL byte accepted"
        failures=$((failures + 1))
    elif ! grep -q "NUL byte" "$tmp/nul-$tag.err"; then
        echo "FAIL nul-byte-input/$compiler: unclear error [$(cat "$tmp/nul-$tag.err")]"
        failures=$((failures + 1))
    else
        echo "PASS nul-byte-input/$compiler"
    fi

    count=$((count + 1))
    deep_blk="$tmp/deep-blk-$tag.flow"
    awk 'BEGIN { for (i = 0; i < 140; i++) printf "jika (1) {\n"; printf "cetak(1);\n"; for (i = 0; i < 140; i++) printf "}\n"; }' > "$deep_blk"
    set +e
    run_compiler "$compiler" "$deep_blk" "$tmp/deep-blk-$tag.c" "$tmp/deep-blk-$tag.err"
    deep_blk_exit=$?
    set -e
    if [ "$deep_blk_exit" -eq 0 ]; then
        echo "FAIL deep-block/$compiler: >128 block nesting accepted"
        failures=$((failures + 1))
    elif ! grep -q "block nesting too deep" "$tmp/deep-blk-$tag.err"; then
        echo "FAIL deep-block/$compiler: unclear error [$(cat "$tmp/deep-blk-$tag.err")]"
        failures=$((failures + 1))
    else
        echo "PASS deep-block/$compiler"
    fi

    count=$((count + 1))
    deep_expr="$tmp/deep-expr-$tag.flow"
    awk 'BEGIN { printf "cetak("; for (i = 0; i < 270; i++) printf "("; printf "1"; for (i = 0; i < 270; i++) printf ")"; printf ");\n"; }' > "$deep_expr"
    set +e
    run_compiler "$compiler" "$deep_expr" "$tmp/deep-expr-$tag.c" "$tmp/deep-expr-$tag.err"
    deep_expr_exit=$?
    set -e
    if [ "$deep_expr_exit" -eq 0 ]; then
        echo "FAIL deep-expr/$compiler: >256 expr nesting accepted"
        failures=$((failures + 1))
    elif ! grep -q "expression too deeply nested" "$tmp/deep-expr-$tag.err"; then
        echo "FAIL deep-expr/$compiler: unclear error [$(cat "$tmp/deep-expr-$tag.err")]"
        failures=$((failures + 1))
    else
        echo "PASS deep-expr/$compiler"
    fi
done

echo "$count checks, $failures failures"
if [ "$failures" -ne 0 ]; then
    exit 1
fi
