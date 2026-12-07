#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

failures=0
count=0

for flow in "$here"/examples/v02/*.flow; do
    name="$(basename "$flow" .flow)"
    expected="$here/examples/v02/$name.expected"
    count=$((count + 1))

    if ! "$here/alir-compiler" "$flow" > "$tmp/$name.alir.c" 2> "$tmp/$name.alir.err"; then
        echo "FAIL $name: alir-compiler could not compile"
        cat "$tmp/$name.alir.err"
        failures=$((failures + 1))
        continue
    fi
    if ! "$here/stage0" "$flow" "$tmp/$name.stage0.c" 2> "$tmp/$name.stage0.err"; then
        echo "FAIL $name: stage0 could not compile"
        cat "$tmp/$name.stage0.err"
        failures=$((failures + 1))
        continue
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/$name.alir.c" -o "$tmp/$name.alir" 2> "$tmp/$name.alir.cc"; then
        echo "FAIL $name: gcc rejected alir-compiler output"
        cat "$tmp/$name.alir.cc"
        failures=$((failures + 1))
        continue
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/$name.stage0.c" -o "$tmp/$name.stage0" 2> "$tmp/$name.stage0.cc"; then
        echo "FAIL $name: gcc rejected stage0 output"
        cat "$tmp/$name.stage0.cc"
        failures=$((failures + 1))
        continue
    fi

    "$tmp/$name.alir" > "$tmp/$name.alir.out"
    "$tmp/$name.stage0" > "$tmp/$name.stage0.out"

    if ! diff -u "$tmp/$name.stage0.out" "$tmp/$name.alir.out" > "$tmp/$name.diff"; then
        echo "FAIL $name: stdout differs (stage0 vs alir-compiler)"
        cat "$tmp/$name.diff"
        failures=$((failures + 1))
        continue
    fi
    if [ -f "$expected" ]; then
        if ! diff -u "$expected" "$tmp/$name.alir.out" > "$tmp/$name.exp.diff"; then
            echo "FAIL $name: stdout differs from expected"
            cat "$tmp/$name.exp.diff"
            failures=$((failures + 1))
            continue
        fi
    fi
    echo "PASS $name"
done

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count v0.2 tests failed"
    exit 1
fi
echo "all $count v0.2 tests passed"
