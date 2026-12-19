#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$tmp/src/examples"
cp "$here/compiler.alir" "$here/compiler.c" "$tmp/src/"
cp "$here/examples/program.flow" "$here/examples/program.expected" \
   "$here/examples/bad.flow" "$tmp/src/examples/"
cp -r "$here/examples/v02" "$tmp/src/examples/"

if [ -e "$tmp/src/stage0.c" ] || [ -e "$tmp/src/transpiler.js" ]; then
    echo "FAIL: standalone tree contains stage0.c or transpiler.js" >&2
    exit 1
fi

"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/src/compiler.c" \
    -o "$tmp/alir"

"$tmp/alir" "$tmp/src/compiler.alir" > "$tmp/compiler2.c"
if ! cmp -s "$tmp/src/compiler.c" "$tmp/compiler2.c"; then
    echo "FAIL: compiler does not reproduce its own bootstrap C" >&2
    exit 1
fi
echo "PASS bootstrap-fixpoint"

failures=0
count=0

compile_run() {
    name="$1"
    src="$2"
    count=$((count + 1))
    if ! "$tmp/alir" "$src" > "$tmp/$name.c" 2>"$tmp/$name.cerr"; then
        echo "FAIL $name: compile"
        cat "$tmp/$name.cerr"
        failures=$((failures + 1))
        return
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
        "$tmp/$name.c" -o "$tmp/$name.bin" 2>"$tmp/$name.cc"; then
        echo "FAIL $name: gcc rejected output"
        cat "$tmp/$name.cc"
        failures=$((failures + 1))
        return
    fi
    set +e
    "$tmp/$name.bin" > "$tmp/$name.out" 2> "$tmp/$name.err"
    actual_exit=$?
    set -e
    if [ "$actual_exit" -ne 0 ]; then
        echo "FAIL $name: program exited $actual_exit"
        cat "$tmp/$name.err"
        failures=$((failures + 1))
        return
    fi
    echo "PASS $name"
}

compile_run program "$tmp/src/examples/program.flow"
actual="$(cat "$tmp/program.out")"
expected="$(cat "$tmp/src/examples/program.expected")"
if [ "$actual" != "$expected" ]; then
    echo "FAIL program: expected '$expected', got '$actual'"
    failures=$((failures + 1))
fi

if "$tmp/alir" "$tmp/src/examples/bad.flow" > "$tmp/bad.c" 2> "$tmp/bad.err"; then
    echo "FAIL bad: invalid input was accepted"
    failures=$((failures + 1))
fi

for flow in "$tmp/src/examples/v02/"*.flow; do
    name="$(basename "$flow" .flow)"
    count=$((count + 1))
    if ! "$tmp/alir" "$flow" > "$tmp/$name.c" 2> "$tmp/$name.cerr"; then
        echo "FAIL $name: compile"
        cat "$tmp/$name.cerr"
        failures=$((failures + 1))
        continue
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
        "$tmp/$name.c" -o "$tmp/$name.bin" 2> "$tmp/$name.cc"; then
        echo "FAIL $name: gcc rejected output"
        cat "$tmp/$name.cc"
        failures=$((failures + 1))
        continue
    fi
    set +e
    "$tmp/$name.bin" > "$tmp/$name.out" 2> "$tmp/$name.err"
    actual_exit=$?
    set -e
    if [ "$actual_exit" -ne 0 ]; then
        echo "FAIL $name: program exited $actual_exit"
        cat "$tmp/$name.err"
        failures=$((failures + 1))
        continue
    fi
    if ! diff -u "$tmp/src/examples/v02/$name.expected" "$tmp/$name.out" \
        > "$tmp/$name.diff"; then
        echo "FAIL $name: output differs from expected"
        cat "$tmp/$name.diff"
        failures=$((failures + 1))
        continue
    fi
    echo "PASS $name"
done

check_case() {
    name="$1"
    expected_exit="$2"
    expected_out="$3"
    expected_err="$4"
    src="$tmp/$name.flow"
    cat > "$src"
    count=$((count + 1))
    if ! "$tmp/alir" "$src" > "$tmp/$name.c" 2> "$tmp/$name.cerr"; then
        echo "FAIL $name: compile"
        cat "$tmp/$name.cerr"
        failures=$((failures + 1))
        return
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
        "$tmp/$name.c" -o "$tmp/$name.bin" 2> "$tmp/$name.cc"; then
        echo "FAIL $name: gcc rejected output"
        cat "$tmp/$name.cc"
        failures=$((failures + 1))
        return
    fi
    set +e
    "$tmp/$name.bin" > "$tmp/$name.out" 2> "$tmp/$name.err"
    actual_exit=$?
    set -e
    actual_out="$(cat "$tmp/$name.out")"
    actual_err="$(cat "$tmp/$name.err")"
    if [ "$actual_exit" != "$expected_exit" ] ||
       [ "$actual_out" != "$expected_out" ] ||
       [ "$actual_err" != "$expected_err" ]; then
        echo "FAIL $name: exit=$actual_exit out=[$actual_out] err=[$actual_err]"
        echo "     expected exit=$expected_exit out=[$expected_out] err=[$expected_err]"
        failures=$((failures + 1))
    else
        echo "PASS $name"
    fi
}

check_reject() {
    name="$1"
    src="$tmp/$name.flow"
    cat > "$src"
    count=$((count + 1))
    set +e
    "$tmp/alir" "$src" > "$tmp/$name.c" 2> "$tmp/$name.err"
    actual=$?
    set -e
    if [ "$actual" -eq 0 ]; then
        echo "FAIL $name: out-of-range constant accepted"
        failures=$((failures + 1))
    elif ! grep -q "out of range" "$tmp/$name.err"; then
        echo "FAIL $name: wrong error"
        cat "$tmp/$name.err"
        failures=$((failures + 1))
    else
        echo "PASS $name"
    fi
}

check_reject oob-constant <<'EOF'
state buf: int[4];
buf[4] = 7;
EOF

check_reject oob-negative-literal <<'EOF'
state buf: int[4];
cetak(buf[-1]);
EOF

check_reject oob-constant-expr <<'EOF'
state buf: int[4];
buf[2 + 3] = 7;
EOF

check_reject oob-constant-expr-precedence <<'EOF'
state buf: int[4];
cetak(buf[1 + 2 * 2]);
EOF

count=$((count + 1))
printf 'state x: int;\nx = ;\n' > "$tmp/line-number.flow"
if "$tmp/alir" "$tmp/line-number.flow" >/dev/null 2>"$tmp/line-number.err"; then
    echo "FAIL line-number: invalid program accepted"
    failures=$((failures + 1))
elif grep -q "^compiler: line 2: " "$tmp/line-number.err"; then
    echo "PASS line-number"
else
    echo "FAIL line-number: missing line number"
    cat "$tmp/line-number.err"
    failures=$((failures + 1))
fi

check_case oob-runtime 1 "" "alir: index out of range (baris 3)" <<'EOF'
state buf: int[4];
state i: int = 4;
buf[i] = 7;
cetak(buf[i]);
EOF

check_case oob-negative 1 "" "alir: index out of range (baris 3)" <<'EOF'
state buf: int[4];
state i: int = 0 - 1;
cetak(buf[i]);
EOF

check_case byte-teks-oob 1 "" "alir: byte_teks out of range (baris 1)" <<'EOF'
cetak(byte_teks("A", 5));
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

check_case add-overflow 1 "" "alir: integer overflow (baris 1)" <<'EOF'
cetak(9223372036854775807 + 1);
EOF

check_case div-zero 1 "" "alir: division by zero (baris 1)" <<'EOF'
cetak(1 / 0);
EOF

check_case mod-zero 1 "" "alir: modulo by zero (baris 1)" <<'EOF'
cetak(1 % 0);
EOF

check_case min-div-neg1 1 "" "alir: integer overflow (baris 2)" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(m / (0 - 1));
EOF

check_case valid-constant-expr 0 $'7' "" <<'EOF'
state buf: int[8];
buf[2 + 3] = 7;
cetak(buf[5]);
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

check_case valid-arith 0 $'42\n3\n1' "" <<'EOF'
cetak(6 * 7);
cetak(7 / 2);
cetak(7 % 3);
EOF

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count standalone checks failed"
    exit 1
fi
echo "all $count standalone checks passed (no stage0.c, no JS)"
