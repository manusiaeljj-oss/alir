#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="${ALIR_SELFHOST:-$(cd "$here/.." && pwd)}"
cc="${CC:-gcc}"
rustc="${RUSTC:-}"
if [ -z "$rustc" ]; then
    if command -v rustc >/dev/null 2>&1; then
        rustc="$(command -v rustc)"
    else
        rustc="$HOME/.cargo/bin/rustc"
    fi
fi
if [ ! -x "$rustc" ]; then
    echo "rust-oracle: rustc not found (set RUSTC or install rustup)" >&2
    exit 2
fi

"$root/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/cases" "$tmp/alir-run" "$tmp/rust-run"

awk -v out="$tmp/cases" '
/^== / {
    name = substr($0, 4)
    dir = name
    sub(/\/[^\/]*$/, "", dir)
    if (dir != name) {
        system("mkdir -p \"" out "/" dir "\"")
    }
    mode = ""
    next
}
/^-- alir$/ { mode = "alir"; next }
/^-- rust$/ { mode = "rust"; next }
{
    if (mode == "alir") {
        print > (out "/" name ".flow")
    } else if (mode == "rust") {
        print > (out "/" name ".rs")
    }
}
' "$here/cases.txt"

run_program() {
    local exe="$1" dir="$2" prefix="$3"
    (
        cd "$dir"
        set +e
        "$exe" >"$prefix.out" 2>"$prefix.err"
        echo $? >"$prefix.code"
    )
}

failures=0
count=0
for flow in "$tmp"/cases/*/*.flow; do
    [ -e "$flow" ] || continue
    name="${flow#"$tmp/cases/"}"
    name="${name%.flow}"
    tag="${name//\//-}"
    rs="$tmp/cases/$name.rs"
    if [ ! -f "$rs" ]; then
        echo "SKIP $name: no Rust equivalent"
        continue
    fi
    count=$((count + 1))

    if ! "$root/alir-compiler" "$flow" >"$tmp/$tag.c" \
        2>"$tmp/$tag.alir.cerr"; then
        echo "FAIL $name: Alir compile"
        echo "     $(<"$tmp/$tag.alir.cerr")"
        failures=$((failures + 1))
        continue
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/$tag.c" \
        -o "$tmp/$tag.alir" 2>"$tmp/$tag.alir.gcc"; then
        echo "FAIL $name: gcc rejected Alir output"
        echo "     $(<"$tmp/$tag.alir.gcc")"
        failures=$((failures + 1))
        continue
    fi

    awk -v rt="$here/runtime.rs" '
        BEGIN {
            printf "include!(\"%s\");\nuse rt::*;\nfn main() {\n", rt
        }
        { print }
        END { print "}" }
    ' "$rs" >"$tmp/$tag.rs"
    if ! "$rustc" --edition 2021 -O "$tmp/$tag.rs" \
        -o "$tmp/$tag.rust" 2>"$tmp/$tag.rust.err"; then
        echo "FAIL $name: rustc rejected equivalent"
        echo "     $(<"$tmp/$tag.rust.err")"
        failures=$((failures + 1))
        continue
    fi

    run_program "$tmp/$tag.alir" "$tmp/alir-run" "$tmp/$tag.alir"
    run_program "$tmp/$tag.rust" "$tmp/rust-run" "$tmp/$tag.rust"

    alir_code="$(<"$tmp/$tag.alir.code")"
    rust_code="$(<"$tmp/$tag.rust.code")"
    alir_out="$(<"$tmp/$tag.alir.out")"
    rust_out="$(<"$tmp/$tag.rust.out")"
    # Diagnostik runtime Alir menambah " (baris N)"; runtime Rust tidak punya
    # pelacakan baris, jadi suffix itu dibuang sebelum dibandingkan.
    alir_err="$(sed -E 's/ \(baris [0-9]+\)$//' "$tmp/$tag.alir.err")"
    rust_err="$(<"$tmp/$tag.rust.err")"

    if [ "$alir_code" != "$rust_code" ] ||
       [ "$alir_out" != "$rust_out" ] ||
       [ "$alir_err" != "$rust_err" ]; then
        echo "FAIL $name: mismatch"
        echo "     alir exit=$alir_code out=[$alir_out] err=[$alir_err]"
        echo "     rust exit=$rust_code out=[$rust_out] err=[$rust_err]"
        failures=$((failures + 1))
    else
        echo "PASS $name"
    fi
done

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count Rust-oracle cases failed"
    exit 1
fi
echo "all $count Rust-oracle cases agree"
