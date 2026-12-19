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

# The generated C must not contain a runtime index check for this program:
# the interval analysis is expected to prove it safe (guards against the
# soundness fixes silently turning into a performance regression).
check_elided() {
    name="$1"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in alir-compiler stage0; do
        count=$((count + 1))
        if [ "$compiler" = stage0 ]; then
            "$here/stage0" "$src" "$tmp/$name.$compiler.c"
        else
            "$here/alir-compiler" "$src" > "$tmp/$name.$compiler.c"
        fi
        if grep -q 'alir_idx((int64_t)' "$tmp/$name.$compiler.c"; then
            echo "FAIL $name/$compiler: runtime index check was not elided"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

OOB='alir: index out of range'

# --- facts from the then-branch must not leak into the else-branch ---
check_case else-inherits-then 1 "" "alir: index out of range (baris 7)" <<'EOF'
state a: int[10];
state x: int = 20;
state c: int = 1;
jika (c == 0) {
    x = 0;
} selain {
    a[x] = 1;
}
cetak(a[0]);
EOF

# Parenthesized assignment must still invalidate the stale range proof.
check_case paren-assign-stale-range 1 "" "alir: index out of range (baris 4)" <<'EOF'
state a: int[10];
state x: int = 5;
(x) = 1000000000;
a[x] = 123;
cetak(a[0]);
EOF

check_case elseif-chain 1 "" "alir: index out of range (baris 9)" <<'EOF'
state a: int[10];
state x: int = 20;
state c: int = 2;
jika (c == 0) {
    x = 0;
} selain jika (c == 1) {
    x = 1;
} selain {
    a[x] = 1;
}
cetak(a[0]);
EOF

# A constant-false condition still parses (and analyses) the dead then-branch.
check_case const-false-dead-then 1 "" "alir: index out of range (baris 6)" <<'EOF'
state a: int[10];
state x: int = 20;
jika (0) {
    x = 0;
} selain {
    a[x] = 1;
}
cetak(a[0]);
EOF

check_case loop-inside-else 1 "" "alir: index out of range (baris 9)" <<'EOF'
state a: int[10];
state n: int = 20;
state i: int = 0;
state c: int = 1;
jika (c == 0) {
    n = 5;
} selain {
    selama (i < n) {
        a[i] = 1;
        i = i + 1;
    }
}
cetak(a[0]);
EOF

# --- the loop condition runs again after every iteration ---
check_case while-condition-stale 1 "" "alir: index out of range (baris 3)" <<'EOF'
state a: int[10];
state x: int = 0;
selama (a[x] == 0) {
    a[0] = 1;
    x = 20;
}
cetak(a[0]);
EOF

# --- loop-interval tracking must stay sound ---
check_case step-then-access 1 "" "alir: index out of range (baris 5)" <<'EOF'
state a: int[10];
state i: int = 0;
selama (i < 10) {
    i = i + 1;
    a[i] = 1;
}
cetak(a[0]);
EOF

check_case descending-step-then-access 1 "" "alir: index out of range (baris 5)" <<'EOF'
state a: int[10];
state i: int = 9;
selama (i >= 0) {
    i = i - 1;
    a[i] = 1;
}
cetak(a[0]);
EOF

check_case double-step 1 "" "alir: index out of range (baris 6)" <<'EOF'
state a: int[10];
state i: int = 0;
selama (i < 10) {
    i = i + 1;
    i = i + 1;
    a[i] = 1;
}
cetak(a[0]);
EOF

check_case bound-assigned-in-body 1 "" "alir: index out of range (baris 5)" <<'EOF'
state a: int[10];
state n: int = 5;
state i: int = 0;
selama (i < n) {
    a[i] = 1;
    n = 50;
    i = i + 1;
}
cetak(a[0]);
EOF

check_case function-changes-bound 1 "" "alir: index out of range (baris 10)" <<'EOF'
state a: int[10];
state n: int = 5;
state i: int = 0;
fungsi grow() -> int {
    n = 20;
    kembali 0;
}
grow();
selama (i < n) {
    a[i] = 1;
    i = i + 1;
}
cetak(a[0]);
EOF

# --- valid programs keep working, and keep their elided checks ---
check_case valid-canonical-loop 0 "9" "" <<'EOF'
state a: int[10];
state i: int = 0;
selama (i < 10) {
    a[i] = i;
    i = i + 1;
}
cetak(a[9]);
EOF

check_case valid-while-condition 0 "1" "" <<'EOF'
state a: int[10];
state x: int = 0;
selama (a[x] == 0) {
    a[0] = 1;
}
cetak(a[0]);
EOF

check_case valid-else-after-const 0 "7" "" <<'EOF'
state a: int[10];
state c: int = 1;
jika (c == 0) {
    a[2] = 1;
} selain {
    a[3] = 7;
}
cetak(a[3]);
EOF

check_elided canonical-loop-elided <<'EOF'
state a: int[10];
state i: int = 0;
selama (i < 10) {
    a[i] = i;
    i = i + 1;
}
cetak(a[9]);
EOF

check_elided descending-loop-elided <<'EOF'
state a: int[10];
state i: int = 9;
selama (i >= 0) {
    a[i] = i;
    i = i - 1;
}
cetak(a[0]);
EOF


# Short-circuit capacity guards in scanner-style conditions must let the
# analysis elide bounds checks for the guarded accesses without trusting stale
# facts from loop entry.
check_elided guarded-while-condition-elided <<'EOF'
state a: int[10];
state k: int = 0;
selama (k >= 0 && k < 10 && a[k] == 0) {
    k = k + 1;
}
cetak(a[0]);
EOF

# Disjunction or equality on guard comparison must not let the guard elide
# subsequent array accesses in the condition.
check_case guard-or-does-not-elide 1 "" "alir: index out of range (baris 3)" <<'EOF'
state a: int[4];
state i: int = 100;
selama (i >= 0 && i < 4 || a[i] == 999) {
    cetak(1);
    i = 0 - 1;
}
cetak(0);
EOF

check_case guard-eq-does-not-elide 1 "" "alir: index out of range (baris 3)" <<'EOF'
state a: int[4];
state i: int = 10;
selama (i >= 0 && i < 4 == salah && a[i] == 999) {
    cetak(1);
    i = 0 - 1;
}
cetak(0);
EOF

# Parenthesized assignment to induction or bound variables inside a loop body
# must disable loop-interval tracking.
check_case paren-assign-in-loop 1 "" "alir: index out of range (baris 5)" <<'EOF'
state a: int[4];
state i: int = 0;
state x: int = 0;
selama (i < 4) {
    x = a[i];
    (i) = 0 - 1;
}
cetak(x);
EOF

check_case paren-bound-in-loop 1 "" "alir: index out of range (baris 5)" <<'EOF'
state a: int[4];
state n: int = 2;
state i: int = 0;
selama (i < n) {
    a[i] = 1;
    (n) = 10;
    i = i + 1;
}
cetak(a[0]);
EOF

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count soundness runs failed"
    exit 1
fi
echo "all $count soundness runs passed"
