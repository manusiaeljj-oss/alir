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
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$dir/reference.c" -o "$tmp/ref" -lm
"$alir" --emit-c "$dir/ukur.alir" > "$tmp/ukur.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/ukur.c" -o "$tmp/ukur.cbin"
ok=0
for inp in "$dir/fixtures"/*.in; do
    name="$(basename "$inp" .in)"
    exp="$dir/fixtures/$name.expected"
    rcf="$dir/fixtures/$name.rc"
    exp_rc=0; [ -f "$rcf" ] && exp_rc="$(tr -d '[:space:]' < "$rcf")"
    mkdir -p "$tmp/$name.i.d" "$tmp/$name.c.d" "$tmp/$name.r.d"
    ri=0; rc=0; rr=0
    set +e
    (cd "$tmp/$name.i.d" && "$alir" "$dir/ukur.alir" < "$inp" > "$tmp/$name.i" 2> "$tmp/$name.ie"); ri=$?
    (cd "$tmp/$name.c.d" && "$tmp/ukur.cbin" < "$inp" > "$tmp/$name.c" 2> "$tmp/$name.ce"); rc=$?
    (cd "$tmp/$name.r.d" && "$tmp/ref" < "$inp" > "$tmp/$name.r" 2> "$tmp/$name.re"); rr=$?
    set -e
    [ "$ri" -eq "$exp_rc" ] && [ "$rc" -eq "$exp_rc" ] && [ "$rr" -eq "$exp_rc" ] || {
        echo "ukur FAIL $name rc interp=$ri C=$rc ref=$rr expected=$exp_rc" >&2; exit 1; }
    for f in "$tmp/$name.i" "$tmp/$name.c" "$tmp/$name.r" "$exp"; do
        cmp -s "$exp" "$f" || { echo "ukur FAIL $name output beda ($f)" >&2; diff -u "$exp" "$f" | head -10 >&2; exit 1; }
    done
    [ ! -s "$tmp/$name.ie" ] && [ ! -s "$tmp/$name.ce" ] || { echo "ukur FAIL $name stderr" >&2; exit 1; }
    if grep -q '"mesh"' "$exp"; then
        for d in i c r; do
            [ -s "$tmp/$name.$d.d/keluaran.stl" ] || { echo "ukur FAIL $name STL $d tidak dibuat" >&2; exit 1; }
        done
        cmp -s "$tmp/$name.i.d/keluaran.stl" "$tmp/$name.c.d/keluaran.stl" || { echo "ukur FAIL $name STL interp != C" >&2; exit 1; }
        [ "$(wc -c < "$tmp/$name.i.d/keluaran.stl")" -eq "$(wc -c < "$tmp/$name.r.d/keluaran.stl")" ] || { echo "ukur FAIL $name ukuran STL acuan beda" >&2; exit 1; }
        cmp -s <(head -c 84 "$tmp/$name.i.d/keluaran.stl") <(head -c 84 "$tmp/$name.r.d/keluaran.stl") || { echo "ukur FAIL $name header STL acuan beda" >&2; exit 1; }
    fi
    ok=$((ok + 1))
done
out="$(ALIR_BIN="$alir" "$dir/ukur" < "$dir/fixtures/dasar.in")"
cmp -s "$dir/fixtures/dasar.expected" <(printf '%s\n' "$out") || { echo "ukur FAIL pembungkus CLI" >&2; exit 1; }
mkdir -p "$tmp/cli_stl.d"
out="$(cd "$tmp/cli_stl.d" && ALIR_BIN="$alir" "$dir/ukur" bangun-stl hasil.stl < "$dir/fixtures/dasar.in")"
printf '%s\n' "$out" | grep -q '"mesh":{"berkas":"hasil.stl".*"tertutup":true' || { echo "ukur FAIL CLI bangun-stl" >&2; exit 1; }
[ -s "$tmp/cli_stl.d/hasil.stl" ] || { echo "ukur FAIL CLI bangun-stl berkas" >&2; exit 1; }
echo "ukur: $ok fixture identik (interp == C == acuan), CLI OK"
