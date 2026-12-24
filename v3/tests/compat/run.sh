#!/usr/bin/env bash
# Korpus emas kompatibilitas v3.5.0 (ADR 0014): interpreter dan C wajib
# identik dengan stdout/stderr/kode keluar yang tersimpan.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/../.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
case "$alir" in
    /*) ;;
    *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;;
esac
cc="${CC:-cc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-compat.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM
ok=0; bad=0
for src in "$here"/*.alir; do
    name="$(basename "$src" .alir)"
    exp="$here/$name.expected"; err="$here/$name.err"; rcf="$here/$name.rc"; inp="/dev/null"
    [ -f "$here/$name.in" ] && inp="$here/$name.in"
    exp_rc=0; [ -f "$rcf" ] && exp_rc="$(tr -d '[:space:]' < "$rcf")"
    [ -f "$exp" ] || : > "$exp"
    [ -f "$err" ] || : > "$tmp/$name.empty"
    er="$err"; [ -f "$er" ] || er="$tmp/$name.empty"
    ri=0; rc=0
    set +e
    "$alir" "$src" < "$inp" > "$tmp/$name.i.out" 2> "$tmp/$name.i.err"; ri=$?
    "$alir" --emit-c "$src" > "$tmp/$name.c" 2> "$tmp/$name.ce" || ri=99
    if [ -f "$tmp/$name.c" ] && [ "$ri" -ne 99 ]; then
        "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/$name.c" -o "$tmp/$name.bin" 2> "$tmp/$name.gcc" || ri=98
        if [ -x "$tmp/$name.bin" ]; then "$tmp/$name.bin" < "$inp" > "$tmp/$name.c.out" 2> "$tmp/$name.c.err"; rc=$?; fi
    fi
    set -e
    good=1
    [ "$ri" -eq "$exp_rc" ] || good=0
    [ "$rc" -eq "$exp_rc" ] || good=0
    cmp -s "$exp" "$tmp/$name.i.out" || good=0
    cmp -s "$exp" "$tmp/$name.c.out" || good=0
    cmp -s "$er" "$tmp/$name.i.err" || good=0
    cmp -s "$er" "$tmp/$name.c.err" || good=0
    if [ "$good" -eq 1 ]; then
        ok=$((ok + 1))
    else
        bad=$((bad + 1))
        echo "compat FAIL: $name (interp rc=$ri C rc=$rc, expected $exp_rc)" >&2
        for f in "$tmp/$name.i.out" "$tmp/$name.c.out" "$tmp/$name.i.err" "$tmp/$name.c.err"; do
            [ -f "$f" ] && { echo "--- $f" >&2; head -5 "$f" >&2; }
        done
        [ -f "$tmp/$name.ce" ] && head -5 "$tmp/$name.ce" >&2 || true
        [ -f "$tmp/$name.gcc" ] && head -5 "$tmp/$name.gcc" >&2 || true
    fi
done
if [ "$bad" -ne 0 ] || [ "$ok" -eq 0 ]; then
    echo "compat: $ok lulus, $bad gagal" >&2
    exit 1
fi
echo "compat: $ok kasus identik"
