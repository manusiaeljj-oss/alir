#!/usr/bin/env bash
# ASan/UBSan untuk compiler v3 (dibangun dari seed) dan C hasil generate.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
root="$(cd "$v3/.." && pwd)"
cc="${CC:-gcc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-san.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

san="-fsanitize=address,undefined,shift,float-divide-by-zero,float-cast-overflow -fno-omit-frame-pointer -g -O1"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}"

"$cc" -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function "$root/selfhost/compiler.c" -o "$tmp/seed"
(cd "$v3" && "$tmp/seed" --fast compiler.alir > "$tmp/v3.c")
"$cc" -std=c11 $san -I"$v3" -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-parentheses-equality "$tmp/v3.c" -o "$tmp/alir-san"

# Mode compiler pada program uji dan sumber compiler sendiri.
for mode in --tokens --parse --typecheck; do
    "$tmp/alir-san" "$mode" "$v3/tests/frontend/ok_v3.alir" > /dev/null
done
"$tmp/alir-san" --kompat-v02 --typecheck "$v3/compiler.alir" > /dev/null
"$tmp/alir-san" --emit-c "$v3/tests/programs/arith.alir" > "$tmp/arith.c"
"$tmp/alir-san" --explain-checks "$v3/tests/programs/shortcircuit.alir" > /dev/null

# Program hasil generate di bawah ASan/UBSan harus cocok dengan expected.
for name in arith arith_literals struct_values shortcircuit zero_values strings builtins \
            gabung_alias gabung_nul gabung_kosong gabung_loop bitops float_core float_math; do
    src="$v3/tests/programs/$name.alir"
    "$tmp/alir-san" --emit-c "$src" > "$tmp/prog.c"
    "$cc" -std=c11 $san -Wall -Wextra -Werror "$tmp/prog.c" -o "$tmp/prog"
    if ! cmp -s "$v3/tests/programs/$name.expected" <("$tmp/prog" 2>/dev/null); then
        echo "SANITIZER: output $name tidak cocok" >&2
        exit 1
    fi
done

# Frame watermark + poison rewind: C hasil generate di bawah ASan/UBSan.
for src in "$v3"/tests/frame/*.alir; do
    name="$(basename "$src" .alir)"
    exp="${src%.alir}.expected"
    "$tmp/alir-san" --poison-rewind --emit-c "$src" > "$tmp/frame_$name.c"
    "$cc" -std=c11 $san -Wall -Wextra -Werror "$tmp/frame_$name.c" -o "$tmp/frame_$name"
    set +e
    ALIR_POISON_REWIND=1 "$tmp/frame_$name" > "$tmp/frame_$name.out" 2> "$tmp/frame_$name.err"
    rc=$?
    set -e
    if grep -q "runtime error\|AddressSanitizer\|UndefinedBehaviorSanitizer" "$tmp/frame_$name.err"; then
        echo "SANITIZER: frame $name melaporkan sanitizer" >&2
        cat "$tmp/frame_$name.err" >&2
        exit 1
    fi
    if [ -f "$exp" ]; then
        if [ "$rc" -ne 0 ] || ! cmp -s "$exp" "$tmp/frame_$name.out"; then
            echo "SANITIZER: output frame $name tidak cocok (rc=$rc)" >&2
            diff -u "$exp" "$tmp/frame_$name.out" >&2 || true
            exit 1
        fi
    else
        if [ "$rc" -ne 70 ] || ! grep -qF "alir panic [bagi-nol]" "$tmp/frame_$name.err"; then
            echo "SANITIZER: panic frame $name tidak terstruktur (rc=$rc)" >&2
            cat "$tmp/frame_$name.err" >&2
            exit 1
        fi
    fi
done

# Panic di bawah sanitizer harus tetap terstruktur (bukan laporan ASan/UBSan).
set +e
"$tmp/alir-san" "$v3/tests/programs/panic_index.alir" > /dev/null 2> "$tmp/pi.err"
rc=$?
set -e
if [ "$rc" -ne 70 ] || ! grep -qF "alir panic [indeks]" "$tmp/pi.err" ||
   grep -q "runtime error\|AddressSanitizer\|UndefinedBehaviorSanitizer" "$tmp/pi.err"; then
    echo "SANITIZER: panic runtime tidak bersih (rc=$rc)" >&2
    cat "$tmp/pi.err" >&2
    exit 1
fi

echo "v3 sanitize: OK"
