#!/usr/bin/env bash
# Uji perilaku v3/tests/lib/sanitizer.sh: probe gagal -> 77/SKIP,
# ALIR_REQUIRE_SANITIZERS=1 -> 1/FAIL, probe berhasil -> 0.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-sanhelper.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM
. "$here/sanitizer.sh"
printf '#!/bin/sh\nexit 1\n' > "$tmp/failcc"
printf '#!/bin/sh\nexit 0\n' > "$tmp/okcc"
chmod +x "$tmp/failcc" "$tmp/okcc"

set +e
out="$(ALIR_REQUIRE_SANITIZERS=0 san_require "$tmp/failcc" "-fsanitize=undefined" "uji" 2>&1)"
rc=$?
set -e
[ "$rc" -eq 77 ] || { echo "sanitizer helper FAIL: skip rc=$rc (harus 77)" >&2; exit 1; }
printf '%s\n' "$out" | grep -qF "SKIP (runtime sanitizer tidak tersedia: " || {
    echo "sanitizer helper FAIL: pesan SKIP tidak ada: $out" >&2; exit 1;
}
set +e
out="$(ALIR_REQUIRE_SANITIZERS=1 san_require "$tmp/failcc" "-fsanitize=undefined" "uji" 2>&1)"
rc=$?
set -e
[ "$rc" -eq 1 ] || { echo "sanitizer helper FAIL: wajib rc=$rc (harus 1)" >&2; exit 1; }
printf '%s\n' "$out" | grep -qF "FAIL: runtime sanitizer tidak tersedia" || {
    echo "sanitizer helper FAIL: pesan FAIL tidak ada: $out" >&2; exit 1;
}
san_require "$tmp/okcc" "-fsanitize=undefined" "uji" >/dev/null
echo "sanitizer helper: skip, wajib, tersedia OK"
