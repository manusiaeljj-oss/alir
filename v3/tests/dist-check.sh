#!/usr/bin/env bash
# Verifikasi paket rilis dari tarball bersih (tanpa memakai working tree).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"
version="$(tr -d '[:space:]' < "$root/VERSION")"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-dist-check.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM

"$root/dist.sh" >/dev/null
tar -C "$tmp" -xzf "$root/dist/alir-$version.tar.gz"
pkg="$tmp/alir-$version"
test -d "$pkg/v3/bench"
python3 "$pkg/v3/tests/docs-check.py" --root "$pkg" --paths-only
make -C "$pkg/v3" all check test
ALIR_BENCH_TIMEOUT="${ALIR_BENCH_TIMEOUT:-2}" make -C "$pkg/v3" bench > "$tmp/bench.out"
grep -q 'array_isi_jumlah' "$tmp/bench.out"
echo "dist-check: OK ($version)"
