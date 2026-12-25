#!/usr/bin/env bash
# Uji pustaka JSON v3.7: emit perakit, tokenizer datar, parse/validasi, differential.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"
alir="${1:-$root/v3/build/alir-v3}"
case "$alir" in /*) ;; *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;; esac
cc="${CC:-cc}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
fail=0; pass=0
ok(){ pass=$((pass+1)); }
bad(){ echo "FAIL: $*" >&2; fail=$((fail+1)); }
for flags in "" "--no-opt" "--no-unboxed" "--no-frame-rewind" "--poison-rewind"; do
    set +e
    "$alir" $flags "$here/selftest.alir" > "$tmp/i.out" 2> "$tmp/i.err"; ri=$?
    "$alir" $flags --emit-c "$here/selftest.alir" > "$tmp/t.c" 2> "$tmp/e.err"; em=$?
    if [ $em -eq 0 ]; then "$cc" -std=c11 -O0 -Wall -Wextra -Werror -I"$root/v3" "$tmp/t.c" -o "$tmp/t.bin" 2> "$tmp/cc.err"; ccrc=$?; else ccrc=99; fi
    if [ $ccrc -eq 0 ]; then "$tmp/t.bin" > "$tmp/c.out" 2> "$tmp/c.err"; rc=$?; else rc=99; touch "$tmp/c.out" "$tmp/c.err"; fi
    set -e
    if [ $ri -eq 0 ] && [ $rc -eq 0 ] && [ $em -eq 0 ] && [ $ccrc -eq 0 ] && cmp -s "$here/selftest.expected" "$tmp/i.out" && cmp -s "$tmp/i.out" "$tmp/c.out" && cmp -s "$tmp/i.err" "$tmp/c.err"; then
        ok
    else
        bad "json selftest gagal flags=[$flags] ri=$ri rc=$rc em=$em cc=$ccrc"
        head -5 "$tmp/e.err" "$tmp/cc.err" "$tmp/i.err" "$tmp/c.err" >&2 || true
        diff -u "$here/selftest.expected" "$tmp/i.out" | head -20 >&2 || true
    fi
done
# Pustaka tidak memakai teks_gabung berulang.
if grep -v '^#' "$here/json.alir" | grep -q 'teks_gabung'; then bad "lib/json/json.alir masih memakai teks_gabung"; else ok; fi
echo "lib/json: $pass lulus, $fail gagal"
[ $fail -eq 0 ]
