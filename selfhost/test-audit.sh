#!/usr/bin/env bash
# Soundness audit regression tests: pipeline, lexer, scope, lvalue ordering.
# Builds the self-host compiler (via build.sh) and checks the fixes from the
# v0.2.3 audit are present and do not regress.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

compiler="$here/alir-compiler"
failures=0
count=0

compile_ok() { # name src
    name="$1"; src="$2"
    count=$((count + 1))
    if ! "$compiler" "$src" > "$tmp/$name.c" 2> "$tmp/$name.cerr"; then
        echo "FAIL $name: compile: $(head -c 200 "$tmp/$name.cerr")"
        failures=$((failures + 1)); return 1
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
        "$tmp/$name.c" -o "$tmp/$name.bin" 2> "$tmp/$name.cc"; then
        echo "FAIL $name: gcc rejected output: $(head -c 300 "$tmp/$name.cc")"
        failures=$((failures + 1)); return 1
    fi
    return 0
}
expect_run() { # name expected
    name="$1"; want="$2"
    count=$((count + 1))
    set +e
    out="$("$tmp/$name.bin" 2> "$tmp/$name.err")"; rc=$?
    set -e
    if [ "$rc" -ne 0 ] || [ "$out" != "$want" ]; then
        echo "FAIL $name: rc=$rc out=[$out] want=[$want] err=$(cat "$tmp/$name.err")"
        failures=$((failures + 1))
    else
        echo "PASS $name"
    fi
}
expect_reject() { # name needle
    name="$1"; needle="$2"
    count=$((count + 1))
    if "$compiler" "$tmp/$name.alir" > "$tmp/$name.c" 2> "$tmp/$name.cerr"; then
        echo "FAIL $name: accepted"
        failures=$((failures + 1))
    elif ! grep -q "$needle" "$tmp/$name.cerr"; then
        echo "FAIL $name: wrong error [$(cat "$tmp/$name.cerr")]"
        failures=$((failures + 1))
    else
        echo "PASS $name"
    fi
}

# 1. Leading-zero integer literals.
printf 'cetak(0000000000000000000001);\n' > "$tmp/leadzero.alir"
compile_ok leadzero "$tmp/leadzero.alir" && expect_run leadzero 1

# 2. Pipeline: INT64_MIN in default and --fast mode.
printf '%s' '-9223372036854775808 -> cetak' > "$tmp/pmin.txt"
count=$((count + 1))
"$compiler" "$tmp/pmin.txt" > "$tmp/pmin.c" 2> "$tmp/pmin.cerr"
if [ -s "$tmp/pmin.c" ] && "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/pmin.c" -o "$tmp/pmin.bin" 2>"$tmp/pmin.cc"; then
    out="$("$tmp/pmin.bin")"
    if [ "$out" = "-9223372036854775808" ]; then echo "PASS pipeline-int64min-default"; else echo "FAIL pipeline-int64min-default out=[$out]"; failures=$((failures + 1)); fi
else
    echo "FAIL pipeline-int64min-default"; failures=$((failures + 1))
fi
count=$((count + 1))
"$compiler" --fast "$tmp/pmin.txt" > "$tmp/pminfast.c" 2> "$tmp/pminfast.cerr"
if [ -s "$tmp/pminfast.c" ] && "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/pminfast.c" -o "$tmp/pminfast.bin" 2>"$tmp/pminfast.cc"; then
    out="$("$tmp/pminfast.bin")"
    if [ "$out" = "-9223372036854775808" ]; then echo "PASS pipeline-int64min-fast"; else echo "FAIL pipeline-int64min-fast out=[$out]"; failures=$((failures + 1)); fi
else
    echo "FAIL pipeline-int64min-fast"; failures=$((failures + 1))
fi

# 3. Pipeline overflow / divide-by-zero / INT64_MIN/-1 rejected at compile time.
printf '%s' '9223372036854775807 -> tambah 1 -> cetak' > "$tmp/pov.txt"
printf '%s' '5 -> bagi 0 -> cetak' > "$tmp/pdz.txt"
printf '%s' '-9223372036854775808 -> bagi -1 -> cetak' > "$tmp/pmindiv.txt"
for c in pov:overflow pdz:division pmindiv:overflow; do
    name="${c%%:*}"; needle="${c##*:}"
    count=$((count + 1))
    if "$compiler" "$tmp/$name.txt" > "$tmp/$name.c" 2> "$tmp/$name.cerr"; then
        echo "FAIL $name: accepted"
        failures=$((failures + 1))
    elif ! grep -q "$needle" "$tmp/$name.cerr"; then
        echo "FAIL $name: wrong error [$(cat "$tmp/$name.cerr")]"
        failures=$((failures + 1))
    else
        echo "PASS $name"
    fi
done

# 4. Trigraph-safe string escaping.
printf 'cetak_teks("??/ ??! ??8 q? ??");\n' > "$tmp/trig.alir"
compile_ok trig "$tmp/trig.alir" && expect_run trig '??/ ??! ??8 q? ??'

# 5. Function body shares scope with parameters; nested blocks may shadow.
cat > "$tmp/pshadow.alir" <<'EOF'
fungsi f(x: int) -> int {
    state x: int = 1;
    kembali x;
}
EOF
expect_reject pshadow 'already declared'

cat > "$tmp/shadow.alir" <<'EOF'
fungsi f(x: int) -> int {
    state y: int;
    y = 0;
    jika (x > 0) {
        state x: int;
        x = 7;
        y = x;
    }
    kembali y;
}
cetak(f(1));
EOF
compile_ok shadow "$tmp/shadow.alir" && expect_run shadow 7

# 6. Parenthesized lvalue and array indexing still type-check and bounds-check.
cat > "$tmp/parenlv.alir" <<'EOF'
state a: int[10];
state x: int;
x = 5;
(x) = 7;
(a)[x] = 42;
(a[x]) = 9;
cetak(a[x]);
EOF
compile_ok parenlv "$tmp/parenlv.alir" && expect_run parenlv 9

# 7. Assignment with an array-index LHS evaluates the address before the RHS
#    (left-to-right) even when the RHS call mutates the index.
cat > "$tmp/assigncall.alir" <<'EOF'
state a: int[10];
state x: int;
fungsi g() -> int {
    x = 100;
    kembali 42;
}
x = 5;
a[x] = g();
cetak(a[5]);
cetak(x);
EOF
compile_ok assigncall "$tmp/assigncall.alir" && expect_run assigncall "$(printf '42\n100')"

# 8. Struct-field array assignment with a mutating RHS call.
cat > "$tmp/sfield.alir" <<'EOF'
struktur P { x: int; y: int; }
state pts: P[10];
state i: int;
fungsi g() -> int {
    i = 100;
    kembali 7;
}
i = 5;
pts[i].x = g();
cetak(pts[5].x);
cetak(i);
EOF
compile_ok sfield "$tmp/sfield.alir" && expect_run sfield "$(printf '7\n100')"

# 9. Large constant expression must not crash the compiler itself.
cat > "$tmp/ccov.alir" <<'EOF'
state x: int;
jika ((1000000000 + 1000000000 + 1000000000 + 1000000000) * (1000000000 + 1000000000 + 1000000000 + 1000000000) > 0) {
    x = 1;
}
cetak(x);
EOF
compile_ok ccov "$tmp/ccov.alir"

# 10. Deep nesting must be rejected, not crash.
python3 - "$tmp" <<'PY'
import sys
T = sys.argv[1]
open(T + '/deepif.alir', 'w').write(
    'state x: int;\nx = 1;\njika (' + '(' * 60000 + 'x' + ')' * 60000 + ') { cetak(1); }\n')
open(T + '/deepidx.alir', 'w').write(
    'state a: int[10];\na[' + '(' * 60000 + '1' + ')' * 60000 + '] = 1;\n')
PY
expect_reject deepif 'too deeply nested'
expect_reject deepidx 'too deeply nested'

if [ "$failures" -ne 0 ]; then
    printf '\n%d of %d audit checks failed\n' "$failures" "$count"
    exit 1
fi
printf '\nall %d audit checks passed\n' "$count"
