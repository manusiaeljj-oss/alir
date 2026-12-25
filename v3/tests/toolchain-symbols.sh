#!/usr/bin/env bash
# Fase 3 v3.7.1: bangun stage-1 (build/compiler.c dari seed) dengan GCC dan
# Clang pada -O2 lalu periksa helper static yang dirujuk lewat label asm
# (ffi_*/env_*) tetap terdefinisi sebagai simbol.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
root="$(cd "$v3/.." && pwd)"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-sym.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM

src="$v3/build/compiler.c"
if [ ! -f "$src" ]; then
    cc="${CC:-cc}"
    "$cc" -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function \
        "$root/selfhost/compiler.c" -o "$tmp/seed"
    (cd "$v3" && "$tmp/seed" --fast compiler.alir > "$tmp/compiler.c")
    src="$tmp/compiler.c"
fi
command -v nm >/dev/null 2>&1 || { echo "toolchain-symbols FAIL: nm tidak tersedia" >&2; exit 1; }

syms="ffi_coll ffi_coll_append ffi_coll_read ffi_coll_pb_write ffi_fcall ffi_fparse ffi_ffmt env_read envptr_null"
tested=0
for comp in gcc clang; do
    if ! command -v "$comp" >/dev/null 2>&1; then
        echo "toolchain-symbols: $comp tidak tersedia, dilewati"
        continue
    fi
    tested=$((tested + 1))
    bin="$tmp/stage1-$comp"
    "$comp" -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function \
        -Wno-unused-variable -Wno-unused-but-set-variable -Wno-parentheses-equality \
        -I"$v3" "$src" -o "$bin"
    nm_out="$tmp/nm-$comp.txt"
    nm "$bin" > "$nm_out"
    for sym in $syms; do
        if ! grep -Eq "[[:space:]][tT][[:space:]]+${sym}$" "$nm_out"; then
            echo "toolchain-symbols FAIL: $comp -O2 tidak mendefinisikan simbol $sym" >&2
            grep -E "(ffi_|env_)" "$nm_out" >&2 || true
            exit 1
        fi
    done
    echo "toolchain-symbols: $comp -O2 9 simbol OK"
done
if [ "$tested" -eq 0 ]; then
    echo "toolchain-symbols FAIL: tidak ada gcc/clang" >&2
    exit 1
fi
echo "toolchain-symbols: OK ($tested compiler)"
