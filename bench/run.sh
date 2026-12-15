#!/usr/bin/env bash
# Build and time the Alir benchmark programs against C, Rust and Go.
# Every program is run RUNS times; the fastest run is reported.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/.." && pwd)"
cc="${CC:-gcc}"
runs="${RUNS:-5}"

if ! command -v "$cc" >/dev/null 2>&1; then
    echo "bench: C compiler '$cc' not found" >&2
    exit 2
fi

rustc="${RUSTC:-}"
if [ -z "$rustc" ]; then
    if command -v rustc >/dev/null 2>&1; then
        rustc="$(command -v rustc)"
    elif [ -x "$HOME/.cargo/bin/rustc" ]; then
        rustc="$HOME/.cargo/bin/rustc"
    fi
fi
have_rust=0
if [ -n "$rustc" ] && [ -x "$rustc" ]; then
    have_rust=1
fi
have_go=0
if command -v go >/dev/null 2>&1; then
    have_go=1
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# Build the self-hosted compiler from compiler.c (also checks the bootstrap fixpoint).
"$root/selfhost/standalone.sh" "$tmp/alir" >/dev/null
alir="$tmp/alir"

now_ms() { date +%s%N; }

# Prints the minimum runtime in ms over $runs runs; leaves stdout in $tmp/last.out.
min_ms() {
    local exe="$1"
    local best="" n t
    local out="$tmp/last.out"
    for ((n = 0; n < runs; n++)); do
        local start end
        start="$(now_ms)"
        "$exe" >"$out"
        end="$(now_ms)"
        t=$(( (end - start) / 1000000 ))
        if [ -z "$best" ] || [ "$t" -lt "$best" ]; then
            best="$t"
        fi
    done
    echo "$best"
}

printf '%-8s %12s %10s %8s %8s %8s\n' "program" "alir-check" "alir-fast" "c -O2" "rust -O" "go"
printf '%-8s %12s %10s %8s %8s %8s\n' "-------" "----------" "---------" "------" "-------" "--"

status=0
for src in "$here"/programs/*.alir; do
    name="$(basename "$src" .alir)"
    dir="$tmp/$name"
    mkdir -p "$dir"

    "$alir" "$src" >"$dir/checked.c"
    "$cc" -std=c11 -O2 -w "$dir/checked.c" -o "$dir/checked"
    "$alir" --fast "$src" >"$dir/fast.c"
    "$cc" -std=c11 -O2 -w "$dir/fast.c" -o "$dir/fast"
    c_bin="-"
    if [ -f "$here/programs/$name.c" ]; then
        "$cc" -std=c11 -O2 -w "$here/programs/$name.c" -o "$dir/c"
        c_bin="$dir/c"
    fi
    rust_bin="-"
    if [ "$have_rust" = 1 ] && [ -f "$here/programs/$name.rs" ]; then
        if "$rustc" --edition 2021 -O "$here/programs/$name.rs" -o "$dir/rust" 2>/dev/null; then
            rust_bin="$dir/rust"
        fi
    fi
    go_bin="-"
    if [ "$have_go" = 1 ] && [ -f "$here/programs/$name.go" ]; then
        if ( cd "$dir" && GO111MODULE=off go build -o go "$here/programs/$name.go" ) 2>/dev/null; then
            go_bin="$dir/go"
        fi
    fi

    checked="$(min_ms "$dir/checked")"
    checked_out="$(cat "$tmp/last.out")"
    fast="$(min_ms "$dir/fast")"
    fast_out="$(cat "$tmp/last.out")"
    c_ms="-"; rust_ms="-"; go_ms="-"

    if [ "$c_bin" != "-" ]; then
        c_ms="$(min_ms "$c_bin")"
        c_out="$(cat "$tmp/last.out")"
        if [ "$c_out" != "$checked_out" ]; then
            echo "bench: $name: C output differs from Alir" >&2
            status=1
        fi
    fi
    if [ "$fast_out" != "$checked_out" ]; then
        echo "bench: $name: --fast output differs from checked" >&2
        status=1
    fi
    if [ "$rust_bin" != "-" ]; then
        rust_ms="$(min_ms "$rust_bin")"
        r_out="$(cat "$tmp/last.out")"
        if [ "$r_out" != "$checked_out" ]; then
            echo "bench: $name: Rust output differs from Alir" >&2
            status=1
        fi
    fi
    if [ "$go_bin" != "-" ]; then
        go_ms="$(min_ms "$go_bin")"
        g_out="$(cat "$tmp/last.out")"
        if [ "$g_out" != "$checked_out" ]; then
            echo "bench: $name: Go output differs from Alir" >&2
            status=1
        fi
    fi

    printf '%-8s %10s ms %8s ms %6s ms %6s ms %6s ms\n' \
        "$name" "$checked" "$fast" "$c_ms" "$rust_ms" "$go_ms"
done

if [ "$have_rust" = 0 ]; then
    echo "bench: rustc not found, Rust column skipped" >&2
fi
if [ "$have_go" = 0 ]; then
    echo "bench: go not found, Go column skipped" >&2
fi

exit "$status"
