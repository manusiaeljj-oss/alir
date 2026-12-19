#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

failures=0
count=0

compile_pair() {
    local name="$1"
    local flow="$2"
    if ! "$here/alir-compiler" "$flow" > "$tmp/$name.alir.c" 2> "$tmp/$name.alir.err"; then
        echo "FAIL $name: alir-compiler could not compile"
        cat "$tmp/$name.alir.err"
        return 1
    fi
    if ! "$here/stage0" "$flow" "$tmp/$name.stage0.c" 2> "$tmp/$name.stage0.err"; then
        echo "FAIL $name: stage0 could not compile"
        cat "$tmp/$name.stage0.err"
        return 1
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/$name.alir.c" -o "$tmp/$name.alir" 2> "$tmp/$name.alir.cc"; then
        echo "FAIL $name: gcc rejected alir-compiler output"
        cat "$tmp/$name.alir.cc"
        return 1
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/$name.stage0.c" -o "$tmp/$name.stage0" 2> "$tmp/$name.stage0.cc"; then
        echo "FAIL $name: gcc rejected stage0 output"
        cat "$tmp/$name.stage0.cc"
        return 1
    fi
    "$tmp/$name.alir" > "$tmp/$name.alir.out"
    "$tmp/$name.stage0" > "$tmp/$name.stage0.out"
    if ! diff -u "$tmp/$name.stage0.out" "$tmp/$name.alir.out" > "$tmp/$name.diff"; then
        echo "FAIL $name: stdout differs (stage0 vs alir-compiler)"
        cat "$tmp/$name.diff"
        return 1
    fi
    return 0
}

expect_error() {
    local name="$1"
    local flow="$2"
    local pattern="$3"
    local rc_alir=0
    local rc_stage0=0

    "$here/alir-compiler" "$flow" > "$tmp/$name.alir.c" 2> "$tmp/$name.alir.err" || rc_alir=$?
    "$here/stage0" "$flow" "$tmp/$name.stage0.c" 2> "$tmp/$name.stage0.err" || rc_stage0=$?

    if [ "$rc_alir" -eq 0 ]; then
        echo "FAIL $name: alir-compiler unexpectedly succeeded"
        return 1
    fi
    if [ "$rc_stage0" -eq 0 ]; then
        echo "FAIL $name: stage0 unexpectedly succeeded"
        return 1
    fi
    if ! grep -Fq "$pattern" "$tmp/$name.alir.err"; then
        echo "FAIL $name: alir-compiler error missing '$pattern'"
        cat "$tmp/$name.alir.err"
        return 1
    fi
    if ! grep -Fq "$pattern" "$tmp/$name.stage0.err"; then
        echo "FAIL $name: stage0 error missing '$pattern'"
        cat "$tmp/$name.stage0.err"
        return 1
    fi
    return 0
}

run_ok() {
    local name="$1"
    local flow="$2"
    local expected="$3"
    count=$((count + 1))
    if ! compile_pair "$name" "$flow"; then
        failures=$((failures + 1))
        return
    fi
    printf '%s' "$expected" > "$tmp/$name.expected"
    if ! diff -u "$tmp/$name.expected" "$tmp/$name.alir.out" > "$tmp/$name.exp.diff"; then
        echo "FAIL $name: stdout differs from expected"
        cat "$tmp/$name.exp.diff"
        failures=$((failures + 1))
        return
    fi
    echo "PASS $name"
}

run_err() {
    local name="$1"
    local flow="$2"
    local pattern="$3"
    count=$((count + 1))
    if expect_error "$name" "$flow" "$pattern"; then
        echo "PASS $name"
    else
        failures=$((failures + 1))
    fi
}

run_ok "main-lib" "$here/examples/modules/main.flow" $'42\n'
run_ok "nested" "$here/examples/modules/nested-main.flow" $'14\n'
run_err "cycle" "$here/examples/modules/cycle-main.flow" "impor siklus"
run_err "duplicate" "$here/examples/modules/dup-main.flow" "nama ganda"

mkdir -p "$tmp/many-imports"
: > "$tmp/many-imports/main.flow"
k=0
while [ "$k" -lt 257 ]; do
    printf 'state m_%d: int = %d;\n' "$k" "$k" > "$tmp/many-imports/m_$k.flow"
    printf 'impor "m_%d.flow";\n' "$k" >> "$tmp/many-imports/main.flow"
    k=$((k + 1))
done
printf 'cetak(m_0);\n' >> "$tmp/many-imports/main.flow"
count=$((count + 1))
rc_many=0
"$here/alir-compiler" "$tmp/many-imports/main.flow" > "$tmp/many.c" 2> "$tmp/many.err" || rc_many=$?
if [ "$rc_many" -eq 0 ] || ! grep -Fq "impor terlalu banyak" "$tmp/many.err"; then
    echo "FAIL many-imports: expected 'impor terlalu banyak', rc=$rc_many"
    cat "$tmp/many.err"
    failures=$((failures + 1))
else
    echo "PASS many-imports"
fi

# A missing import must not echo a path/token from another file in diagnostics.
mkdir -p "$tmp/missing"
printf 'impor "RAHASIA_IMPOR_7f3.flow";\ncetak(1);\n' > "$tmp/missing/main.flow"
count=$((count + 1))
missing_ok=1
for pair in "alir-compiler:$tmp/missing.main.alir" "stage0:$tmp/missing.main.stage0"; do
    tool="${pair%%:*}"
    base="${pair#*:}"
    rc_missing=0
    if [ "$tool" = stage0 ]; then
        "$here/stage0" "$tmp/missing/main.flow" "$base.c" 2> "$base.err" || rc_missing=$?
    else
        "$here/alir-compiler" "$tmp/missing/main.flow" > "$base.c" 2> "$base.err" || rc_missing=$?
    fi
    if [ "$rc_missing" -eq 0 ] ||
       ! grep -Fq "impor tidak bisa membaca file" "$base.err" ||
       grep -Fq "RAHASIA_IMPOR_7f3" "$base.err"; then
        echo "FAIL missing-import/$tool: rc=$rc_missing or echoed path token"
        cat "$base.err"
        missing_ok=0
    fi
done
if [ "$missing_ok" -eq 1 ]; then
    echo "PASS missing-import-no-path-echo"
else
    failures=$((failures + 1))
fi

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count module tests failed"
    exit 1
fi
echo "all $count module tests passed"
