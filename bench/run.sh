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

# Times $runs runs of $exe, appends "program<TAB>impl<TAB>microseconds" lines
# to $tmp/times.tsv and leaves the last run's stdout in $tmp/last.out.
time_runs() {
    local name="$1" impl="$2" exe="$3"
    local out="$tmp/last.out" n start end
    for ((n = 0; n < runs; n++)); do
        start="$(now_ms)"
        "$exe" >"$out"
        end="$(now_ms)"
        printf '%s\t%s\t%s\n' "$name" "$impl" "$(( (end - start) / 1000 ))" >>"$tmp/times.tsv"
    done
}

# Environment, so a result can be reproduced and compared fairly.
{
    echo "date: $(date -u +%Y-%m-%dT%H:%MZ)"
    echo "alir: $(cat "$root/VERSION" 2>/dev/null || echo unknown) ($(git -C "$root" rev-parse --short HEAD 2>/dev/null || echo no-git))"
    echo "cpu: $(grep -m1 'model name' /proc/cpuinfo 2>/dev/null | cut -d: -f2- | sed 's/^ //' || true) x$(nproc 2>/dev/null || echo ?)"
    echo "kernel: $(uname -sr)"
    echo "cc: $("$cc" --version | head -n1) (-std=c11 -O2)"
    if [ "$have_rust" = 1 ]; then echo "rust: $("$rustc" --version)"; fi
    if [ "$have_go" = 1 ]; then echo "go: $(go version)"; fi
    echo "runs: $runs per program"
} >"$tmp/env.txt"
: >"$tmp/times.tsv"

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

    # Rust with integer-overflow checks on is the fair counterpart of alir-check.
    rustc_bin="-"
    if [ "$have_rust" = 1 ] && [ -f "$here/programs/$name.rs" ]; then
        if "$rustc" --edition 2021 -O -C overflow-checks=on "$here/programs/$name.rs" -o "$dir/rust-checked" 2>/dev/null; then
            rustc_bin="$dir/rust-checked"
        fi
    fi

    time_runs "$name" alir-check "$dir/checked"
    checked_out="$(cat "$tmp/last.out")"
    time_runs "$name" alir-fast "$dir/fast"
    fast_out="$(cat "$tmp/last.out")"

    if [ "$c_bin" != "-" ]; then
        time_runs "$name" c-O2 "$c_bin"
        if [ "$(cat "$tmp/last.out")" != "$checked_out" ]; then
            echo "bench: $name: C output differs from Alir" >&2
            status=1
        fi
    fi
    if [ "$fast_out" != "$checked_out" ]; then
        echo "bench: $name: --fast output differs from checked" >&2
        status=1
    fi
    if [ "$rust_bin" != "-" ]; then
        time_runs "$name" rust-O "$rust_bin"
        if [ "$(cat "$tmp/last.out")" != "$checked_out" ]; then
            echo "bench: $name: Rust output differs from Alir" >&2
            status=1
        fi
    fi
    if [ "$rustc_bin" != "-" ]; then
        time_runs "$name" rust-O-overflow-checks "$rustc_bin"
        if [ "$(cat "$tmp/last.out")" != "$checked_out" ]; then
            echo "bench: $name: Rust (overflow-checks) output differs from Alir" >&2
            status=1
        fi
    fi
    if [ "$go_bin" != "-" ]; then
        time_runs "$name" go "$go_bin"
        if [ "$(cat "$tmp/last.out")" != "$checked_out" ]; then
            echo "bench: $name: Go output differs from Alir" >&2
            status=1
        fi
    fi
done

if [ "$have_rust" = 0 ]; then
    echo "bench: rustc not found, Rust column skipped" >&2
fi
if [ "$have_go" = 0 ]; then
    echo "bench: go not found, Go column skipped" >&2
fi

report_args=("$tmp/times.tsv" "$tmp/env.txt")
if [ -n "${MD:-}" ]; then
    report_args+=(--md "${OUT:-$here/RESULTS.md}")
fi
python3 "$here/report.py" "${report_args[@]}" || status=1

exit "$status"
