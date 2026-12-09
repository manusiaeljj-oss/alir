#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"
out="${1:-$here/build/alir-standalone}"

mkdir -p "$(dirname "$out")"

"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$here/compiler.c" -o "$out"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

"$out" "$here/compiler.alir" > "$tmp/compiler.c"
if ! cmp -s "$here/compiler.c" "$tmp/compiler.c"; then
    echo "standalone: bootstrap fixpoint mismatch" >&2
    exit 1
fi

echo "built $out (bootstrap fixpoint unchanged)"
