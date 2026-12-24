#!/usr/bin/env bash
# Uji penerimaan ukur: interpreter == C == implementasi acuan C == fixture.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
dir="$here"
v3="$(cd "$dir/../../v3" && pwd)"
alir="${1:-$v3/build/alir-v3}"
case "$alir" in /*) ;; *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;; esac
cc="${CC:-cc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-ukur.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$dir/reference.c" -o "$tmp/ref"
"$alir" --emit-c "$dir/ukur.alir" > "$tmp/ukur.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/ukur.c" -o "$tmp/ukur.cbin"
ok=0
for inp in "$dir/fixtures"/*.in; do
    name="$(basename "$inp" .in)"
    exp="$dir/fixtures/$name.expected"
    rcf="$dir/fixtures/$name.rc"
    exp_rc=0; [ -f "$rcf" ] && exp_rc="$(tr -d '[:space:]' < "$rcf")"
    ri=0; rc=0; rr=0
    set +e
    "$alir" "$dir/ukur.alir" < "$inp" > "$tmp/$name.i" 2> "$tmp/$name.ie"; ri=$?
    "$tmp/ukur.cbin" < "$inp" > "$tmp/$name.c" 2> "$tmp/$name.ce"; rc=$?
    "$tmp/ref" < "$inp" > "$tmp/$name.r" 2> "$tmp/$name.re"; rr=$?
    set -e
    [ "$ri" -eq "$exp_rc" ] && [ "$rc" -eq "$exp_rc" ] && [ "$rr" -eq "$exp_rc" ] || {
        echo "ukur FAIL $name rc interp=$ri C=$rc ref=$rr expected=$exp_rc" >&2; exit 1; }
    for f in "$tmp/$name.i" "$tmp/$name.c" "$tmp/$name.r" "$exp"; do
        cmp -s "$exp" "$f" || { echo "ukur FAIL $name output beda ($f)" >&2; diff -u "$exp" "$f" | head -10 >&2; exit 1; }
    done
    [ ! -s "$tmp/$name.ie" ] && [ ! -s "$tmp/$name.ce" ] || { echo "ukur FAIL $name stderr" >&2; exit 1; }
    ok=$((ok + 1))
done
out="$(ALIR_BIN="$alir" "$dir/ukur" < "$dir/fixtures/dasar.in")"
cmp -s "$dir/fixtures/dasar.expected" <(printf '%s\n' "$out") || { echo "ukur FAIL pembungkus CLI" >&2; exit 1; }
echo "ukur: $ok fixture identik (interp == C == acuan), CLI OK"
