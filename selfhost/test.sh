#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

"$here/alir-compiler" "$here/examples/program.flow" > "$tmp/program.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/program.c" -o "$tmp/program"
actual="$("$tmp/program")"
expected="$(cat "$here/examples/program.expected")"
if [ "$actual" != "$expected" ]; then
    echo "FAIL: expected '$expected', got '$actual'" >&2
    exit 1
fi

if "$here/alir-compiler" "$here/examples/bad.flow" > "$tmp/bad.c" 2> "$tmp/bad.err"; then
    echo "FAIL: invalid input was accepted" >&2
    exit 1
fi

"$here/alir-compiler" "$here/compiler.alir" > "$tmp/compiler.c"
if ! cmp "$here/compiler.c" "$tmp/compiler.c" > /dev/null; then
    echo "FAIL: compiler.c is not the self-hosting fixpoint" >&2
    exit 1
fi

echo "selfhost tests passed (fixpoint byte-identical)"
