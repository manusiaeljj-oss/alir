#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [ ! -f "$here/stage0.c" ]; then
    echo "capacity tests skipped (standalone tree has no stage0.c)"
    exit 0
fi

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

failures=0
count=0

run_compile() {
    compiler="$1"
    src="$2"
    out="$3"
    err="$4"
    if [ "$compiler" = stage0 ]; then
        "$here/stage0" "$src" "$out" 2>"$err"
    else
        "$here/alir-compiler" "$src" >"$out" 2>"$err"
    fi
}

check_compile() {
    name="$1"
    compiler="$2"
    src="$3"
    expect="$4"
    needle="${5:-}"
    count=$((count + 1))
    tag="$(printf '%s' "$compiler" | tr '/' '-')"
    set +e
    run_compile "$compiler" "$src" "$tmp/$name.$tag.c" \
        "$tmp/$name.$tag.err"
    rc=$?
    set -e
    if [ "$expect" = accept ]; then
        if [ "$rc" -ne 0 ]; then
            echo "FAIL capacity/$name/$compiler: rejected"
            cat "$tmp/$name.$tag.err"
            failures=$((failures + 1))
        else
            echo "PASS capacity/$name/$compiler"
        fi
    else
        if [ "$rc" -eq 0 ]; then
            echo "FAIL capacity/$name/$compiler: accepted"
            failures=$((failures + 1))
        elif [ -n "$needle" ] && ! grep -q "$needle" "$tmp/$name.$tag.err"; then
            echo "FAIL capacity/$name/$compiler: wrong error [$(cat "$tmp/$name.$tag.err")]"
            failures=$((failures + 1))
        else
            echo "PASS capacity/$name/$compiler"
        fi
    fi
}

for n in 512 513; do
    awk -v n="$n" 'BEGIN {
        for (i = 0; i < n; i++)
            printf "fungsi f%d(x: int) -> int { kembali x + %d; }\n", i, i
        print "cetak(f0(1));"
    }' > "$tmp/funcs$n.flow"
done
check_compile funcs-512 alir-compiler "$tmp/funcs512.flow" accept
check_compile funcs-512 stage0 "$tmp/funcs512.flow" accept
check_compile funcs-513 alir-compiler "$tmp/funcs513.flow" reject "too many functions"
check_compile funcs-513 stage0 "$tmp/funcs513.flow" accept

for n in 2047 2048; do
    awk -v n="$n" 'BEGIN {
        print "fungsi g() -> int {"
        print "    state t: int = 0;"
        for (i = 0; i < n; i++) {
            printf "    state v%d: int = 1;\n", i
            printf "    t = t + v%d;\n", i
        }
        print "    kembali t;"
        print "}"
        print "cetak(g());"
    }' > "$tmp/locals$n.flow"
done
check_compile locals-2047 alir-compiler "$tmp/locals2047.flow" accept
check_compile locals-2047 stage0 "$tmp/locals2047.flow" accept
check_compile locals-2048 alir-compiler "$tmp/locals2048.flow" accept
check_compile locals-2048 stage0 "$tmp/locals2048.flow" reject "too many variables"

for n in 127 128 300; do
    awk -v n="$n" 'BEGIN {
        printf "state x: int = "
        for (i = 0; i < n; i++) {
            if (i > 0) printf " + "
            printf "1"
        }
        print ";"
        print "cetak(x);"
    }' > "$tmp/flat$n.flow"
done
check_compile flat-127 alir-compiler "$tmp/flat127.flow" accept
check_compile flat-127 stage0 "$tmp/flat127.flow" accept
check_compile flat-128 alir-compiler "$tmp/flat128.flow" reject "expression too complex"
check_compile flat-128 stage0 "$tmp/flat128.flow" accept
check_compile flat-300 alir-compiler "$tmp/flat300.flow" reject "expression too complex"
check_compile flat-300 stage0 "$tmp/flat300.flow" accept

awk 'BEGIN {
    print "state x: int = 300;"
    print "jika (x == 0) {"
    print "    cetak(0);"
    for (i = 1; i < 300; i++) {
        printf "} selain jika (x == %d) {\n", i
        printf "    cetak(%d);\n", i
    }
    print "} selain {"
    print "    cetak(-1);"
    print "}"
}' > "$tmp/elseif300.flow"
check_compile elseif-300 alir-compiler "$tmp/elseif300.flow" accept
check_compile elseif-300 stage0 "$tmp/elseif300.flow" reject "block nesting too deep"

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count capacity checks failed"
    exit 1
fi
echo "all $count capacity checks passed"
