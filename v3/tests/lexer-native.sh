#!/usr/bin/env bash
# Differential lexer native (v3/native/lexer.alir) vs `alir-v3 --tokens`.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
root="$(cd "$v3/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
cc="${CC:-cc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-lexnat.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM

"$alir" --emit-c "$v3/native/lexer.alir" > "$tmp/lexer.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/lexer.c" -o "$tmp/lexer"

ok=0
bad=0
while IFS= read -r f; do
    set +e
    "$alir" --tokens "$f" > "$tmp/a.out" 2> "$tmp/a.err"
    r1=$?
    "$tmp/lexer" "$f" > "$tmp/b.out" 2> "$tmp/b.err"
    r2=$?
    set -e
    if [ "$r1" -eq "$r2" ] && cmp -s "$tmp/a.out" "$tmp/b.out" &&
       cmp -s "$tmp/a.err" "$tmp/b.err"; then
        ok=$((ok + 1))
    else
        bad=$((bad + 1))
        echo "LEXER-NATIVE DIFF: $f (rc $r1/$r2)" >&2
        if [ "$bad" -le 2 ]; then
            diff -u "$tmp/a.out" "$tmp/b.out" | head -10 >&2 || true
            diff -u "$tmp/a.err" "$tmp/b.err" | head -10 >&2 || true
        fi
    fi
done < <(find "$v3/tests" "$v3/stdlib" "$root/selfhost/examples" -type f \
              \( -name '*.alir' -o -name '*.flow' \) 2>/dev/null | sort -u)

if [ "$bad" -ne 0 ] || [ "$ok" -eq 0 ]; then
    echo "lexer-native: $ok sama, $bad beda" >&2
    exit 1
fi
echo "lexer-native: $ok berkas identik, 0 mismatch"
