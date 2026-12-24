#!/usr/bin/env bash
# Uji penerimaan alir-token v3.5: fixture minbpe, round-trip, interpreter vs C,
# dogfooding `alir run`.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"
v3="$root/v3"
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
tmp="$(mktemp -d "$base/alir-token.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM
fx="$here/fixtures"
src="$here/main.alir"

"$alir" --emit-c "$src" > "$tmp/tok.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/tok.c" -o "$tmp/tok"

# Interpreter dan C: train -> model identik dengan minbpe.
for mode in interp C; do
    if [ "$mode" = interp ]; then
        "$alir" "$src" -- train "$fx/corpus.txt" 300 "$tmp/$mode.model" > "$tmp/$mode.train.out" 2> "$tmp/$mode.train.err"
    else
        "$tmp/tok" train "$fx/corpus.txt" 300 "$tmp/$mode.model" > "$tmp/$mode.train.out" 2> "$tmp/$mode.train.err"
    fi
    [ ! -s "$tmp/$mode.train.err" ] || { echo "alir-token FAIL train $mode stderr" >&2; cat "$tmp/$mode.train.err" >&2; exit 1; }
    cmp -s "$tmp/$mode.model" "$fx/corpus.model" || { echo "alir-token FAIL model $mode beda minbpe" >&2; exit 1; }

    # Encode korpus dan holdout: stdout harus identik dengan fixture.
    if [ "$mode" = interp ]; then
        "$alir" "$src" -- encode "$fx/corpus.model" "$fx/corpus.txt" > "$tmp/$mode.corpus.ids"
        "$alir" "$src" -- encode "$fx/corpus.model" "$fx/holdout.txt" > "$tmp/$mode.holdout.ids"
    else
        "$tmp/tok" encode "$fx/corpus.model" "$fx/corpus.txt" > "$tmp/$mode.corpus.ids"
        "$tmp/tok" encode "$fx/corpus.model" "$fx/holdout.txt" > "$tmp/$mode.holdout.ids"
    fi
    cmp -s "$tmp/$mode.corpus.ids" "$fx/corpus.ids" || { echo "alir-token FAIL corpus ids $mode" >&2; exit 1; }
    cmp -s "$tmp/$mode.holdout.ids" "$fx/holdout.ids" || { echo "alir-token FAIL holdout ids $mode" >&2; exit 1; }

    # Decode round-trip byte-identik.
    if [ "$mode" = interp ]; then
        "$alir" "$src" -- decode "$fx/corpus.model" "$tmp/$mode.corpus.ids" "$tmp/$mode.corpus.out"
        "$alir" "$src" -- decode "$fx/corpus.model" "$tmp/$mode.holdout.ids" "$tmp/$mode.holdout.out"
    else
        "$tmp/tok" decode "$fx/corpus.model" "$tmp/$mode.corpus.ids" "$tmp/$mode.corpus.out"
        "$tmp/tok" decode "$fx/corpus.model" "$tmp/$mode.holdout.ids" "$tmp/$mode.holdout.out"
    fi
    cmp -s "$tmp/$mode.corpus.out" "$fx/corpus.txt" || { echo "alir-token FAIL roundtrip corpus $mode" >&2; exit 1; }
    cmp -s "$tmp/$mode.holdout.out" "$fx/holdout.txt" || { echo "alir-token FAIL roundtrip holdout $mode" >&2; exit 1; }
done
cmp -s "$tmp/interp.model" "$tmp/C.model" || { echo "alir-token FAIL model interp vs C" >&2; exit 1; }
cmp -s "$tmp/interp.corpus.ids" "$tmp/C.corpus.ids" || { echo "alir-token FAIL ids interp vs C" >&2; exit 1; }

# Dogfooding tooling: `alir run` (C) dan `--interp`.
if [ -x "$v3/alir" ]; then
    ALIR_BIN="$alir" "$v3/alir" run "$src" -- train "$fx/corpus.txt" 300 "$tmp/run.model" >/dev/null 2>"$tmp/run.err"
    cmp -s "$tmp/run.model" "$fx/corpus.model" || { echo "alir-token FAIL alir run train" >&2; cat "$tmp/run.err" >&2; exit 1; }
    ALIR_BIN="$alir" "$v3/alir" run --interp "$src" -- encode "$fx/corpus.model" "$fx/holdout.txt" > "$tmp/runi.ids" 2>"$tmp/runi.err"
    cmp -s "$tmp/runi.ids" "$fx/holdout.ids" || { echo "alir-token FAIL alir run --interp encode" >&2; cat "$tmp/runi.err" >&2; exit 1; }
fi

echo "alir-token: model/ids/decode identik minbpe, interp == C, round-trip OK"
