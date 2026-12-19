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

check_case oob-line 1 "" "alir: index out of range (baris 3)" <<'EOF'
state buf: int[3] = {10, 20, 30};
state i: int = 3;
cetak(buf[i]);
EOF

check_case overflow-line 1 "" "alir: integer overflow (baris 2)" <<'EOF'
state m: int = 9223372036854775807;
cetak(m + 1);
EOF

check_case div-zero-line 1 "" "alir: division by zero (baris 1)" <<'EOF'
cetak(10 / 0);
EOF

check_case mod-zero-line 1 "" "alir: modulo by zero (baris 1)" <<'EOF'
cetak(10 % 0);
EOF

check_case neg-overflow-line 1 "" "alir: integer overflow (baris 3)" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
state x: int = 1;
cetak(-m);
EOF

check_case null-teks-line 1 "" "alir: cetak_teks on null text (baris 2)" <<'EOF'
state s: teks;
cetak_teks(s);
EOF

check_case freed-teks-line 1 "" "alir: cetak_teks on null text (baris 3)" <<'EOF'
state a: teks = teks_salin("x");
bebas_teks(a);
cetak_teks(a);
EOF

check_case ptr-bounds-line 1 "" "alir: ptr_set di luar batas (baris 3)" <<'EOF'
state p: ptr;
p = alok(4);
ptr_set(p, 4, 1);
bebas(p);
EOF

check_case daftar-bounds-line 1 "" "alir: indeks daftar di luar batas (baris 4)" <<'EOF'
state d: daftar_int;
d = daftar_baru();
daftar_dorong(d, 7);
cetak(daftar_ambil(d, 1));
daftar_bebas(d);
EOF

check_case callee-line 1 "1" "alir: division by zero (baris 2)" <<'EOF'
fungsi bagi(x: int) -> int {
    kembali 100 / x;
}
cetak(1);
cetak(bagi(0));
EOF

check_case while-condition-line 1 "" "alir: index out of range (baris 3)" <<'EOF'
state buf: int[2] = {1, 1};
state i: int = 0;
selama (buf[i] == 1) {
    i = i + 1;
}
EOF

check_case if-condition-line 1 "" "alir: index out of range (baris 3)" <<'EOF'
state buf: int[2] = {1, 2};
state i: int = 2;
jika (buf[i] == 0) {
    cetak(1);
}
EOF

check_case global-init-line 1 "" "alir: division by zero (baris 2)" <<'EOF'
state a: int = 1;
state b: int = 1 / 0;
EOF

check_case multiline-stmt-start-line 1 "" "alir: division by zero (baris 2)" <<'EOF'
state x: int = 1;
cetak(
    x / 0
);
EOF

# Default output must track the source line; --fast must not pay for it.
src="$tmp/modes.flow"
cat > "$src" <<'EOF'
state a: int = 1;
cetak(a + 2);
EOF
for compiler in alir-compiler stage0; do
    count=$((count + 1))
    if [ "$compiler" = stage0 ]; then
        "$here/stage0" "$src" "$tmp/modes.$compiler.def.c" \
            2>"$tmp/modes.$compiler.err"
        "$here/stage0" --fast "$src" "$tmp/modes.$compiler.fast.c" \
            2>>"$tmp/modes.$compiler.err"
    else
        "$here/alir-compiler" "$src" >"$tmp/modes.$compiler.def.c" \
            2>"$tmp/modes.$compiler.err"
        "$here/alir-compiler" --fast "$src" >"$tmp/modes.$compiler.fast.c" \
            2>>"$tmp/modes.$compiler.err"
    fi
    if ! grep -q '_Thread_local int64_t alir_baris' \
            "$tmp/modes.$compiler.def.c" ||
       ! grep -q 'alir_baris = 2;' "$tmp/modes.$compiler.def.c"; then
        echo "FAIL modes/$compiler: default output lacks line tracking"
        failures=$((failures + 1))
    elif grep -q 'alir_baris = ' "$tmp/modes.$compiler.fast.c"; then
        echo "FAIL modes/$compiler: --fast output still tracks lines"
        failures=$((failures + 1))
    else
        echo "PASS modes/$compiler"
    fi
done

echo "all $count diagnostic runs passed"
if [ "$failures" -ne 0 ]; then
    echo "$failures of $count diagnostic runs failed"
    exit 1
fi
