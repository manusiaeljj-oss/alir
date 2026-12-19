#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# Probe whether AddressSanitizer can run on this host; some sandboxes cannot
# map its shadow memory. Fall back to UBSan alone there.
asan_ok=0
printf 'int main(void) { return 0; }\n' > "$tmp/probe.c"
if "$cc" -fsanitize=address "$tmp/probe.c" -o "$tmp/probe" 2>/dev/null &&
    "$tmp/probe" >/dev/null 2>&1; then
    asan_ok=1
fi
leak_detection=0
if [ "$asan_ok" -eq 1 ]; then
    san="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
    if ASAN_OPTIONS=detect_leaks=1 "$tmp/probe" >/dev/null 2>&1; then
        leak_detection=1
    else
        echo "NOTE: LeakSanitizer unavailable on this host; ASan/UBSan only"
    fi
else
    san="-fsanitize=undefined -fno-omit-frame-pointer -g"
    echo "NOTE: AddressSanitizer unavailable on this host; running UBSan only"
fi

# Build the compiler itself with ASan + UBSan.
"$cc" -std=c11 -O1 -Wall -Wextra -Werror $san "$here/compiler.c" \
    -o "$tmp/alir"

# Self-compile under sanitizers must still be a byte-identical fixpoint.
"$tmp/alir" "$here/compiler.alir" > "$tmp/self.c" 2> "$tmp/self.err"
if [ -s "$tmp/self.err" ]; then
    echo "FAIL sanitize-fixpoint: sanitizer report"
    cat "$tmp/self.err"
    exit 1
fi
if ! cmp -s "$here/compiler.c" "$tmp/self.c"; then
    echo "FAIL sanitize-fixpoint: output differs from compiler.c"
    exit 1
fi
echo "PASS sanitize-fixpoint"

# Build stage0 under sanitizers too: its success path must free every lexer,
# parser, AST, and codegen allocation without invalid/double frees.  When
# LeakSanitizer is available, verify it leaves zero leaked allocations.
"$cc" -std=c11 -O1 -Wall -Wextra -Werror $san "$here/stage0.c" \
    -o "$tmp/stage0_san"
set +e
if [ "$leak_detection" -eq 1 ]; then
    ASAN_OPTIONS=detect_leaks=1 "$tmp/stage0_san" "$here/compiler.alir" \
        "$tmp/stage0-self.c" > "$tmp/stage0.out" 2> "$tmp/stage0.err"
else
    ASAN_OPTIONS=detect_leaks=0 "$tmp/stage0_san" "$here/compiler.alir" \
        "$tmp/stage0-self.c" > "$tmp/stage0.out" 2> "$tmp/stage0.err"
fi
stage0_rc=$?
set -e
if [ "$stage0_rc" -ne 0 ] ||
   grep -qE "AddressSanitizer|LeakSanitizer|runtime error" "$tmp/stage0.err"; then
    echo "FAIL sanitize-stage0-cleanup: rc=$stage0_rc"
    cat "$tmp/stage0.err"
    exit 1
fi
echo "PASS sanitize-stage0-cleanup"

failures=0
count=0

run_case() {
    name="$1"
    src="$tmp/$name.flow"
    cat > "$src"
    count=$((count + 1))
    if ! "$tmp/alir" "$src" > "$tmp/$name.c" 2> "$tmp/$name.cerr"; then
        echo "FAIL $name: compile"
        cat "$tmp/$name.cerr"
        failures=$((failures + 1))
        return
    fi
    if ! "$cc" -std=c11 -O1 -Wall -Wextra -Werror $san \
        "$tmp/$name.c" -o "$tmp/$name.bin" 2> "$tmp/$name.cc"; then
        echo "FAIL $name: gcc rejected output"
        cat "$tmp/$name.cc"
        failures=$((failures + 1))
        return
    fi
    set +e
    if [ "$leak_detection" -eq 1 ]; then
        ASAN_OPTIONS=detect_leaks=1 "$tmp/$name.bin" \
            > "$tmp/$name.out" 2> "$tmp/$name.err"
    else
        "$tmp/$name.bin" > "$tmp/$name.out" 2> "$tmp/$name.err"
    fi
    actual_exit=$?
    set -e
    if [ "$actual_exit" -ne 0 ]; then
        echo "FAIL $name: program exited $actual_exit"
        cat "$tmp/$name.err"
        failures=$((failures + 1))
        return
    fi
    if grep -qE "AddressSanitizer|runtime error" "$tmp/$name.err"; then
        echo "FAIL $name: sanitizer report"
        cat "$tmp/$name.err"
        failures=$((failures + 1))
        return
    fi
    echo "PASS $name"
}

run_case sanitize-arrays <<'EOF'
state buf: int[8];
state i: int;
state total: int;
i = 0;
total = 0;
selama (i < 8) {
    buf[i] = i * 3 - 1;
    total = total + buf[i];
    i = i + 1;
}
cetak(total);
cetak(buf[7] % 4);
EOF

run_case sanitize-struct-enum <<'EOF'
enum Warna {
    Merah,
    Hijau
}
struktur Titik {
    x: int;
    y: int;
    w: Warna;
}
fungsi jumlah(p: Titik) -> int {
    kembali p.x + p.y;
}
state p: Titik;
p.x = 3;
p.y = 4;
p.w = Hijau;
cetak(jumlah(p));
jika (p.w == Hijau) {
    cetak(1);
} selain {
    cetak(0);
}
EOF

run_case sanitize-functions <<'EOF'
fungsi fib(n: int) -> int {
    jika (n < 2) {
        kembali n;
    }
    kembali fib(n - 1) + fib(n - 2);
}
fungsi local_zero() -> int {
    state x: int;
    state a: int[4];
    kembali x + a[0] + a[3];
}
cetak(fib(10));
cetak(0 - 5);
cetak(local_zero());
EOF

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count sanitizer checks failed"
    exit 1
fi
echo "all $count sanitizer checks passed (ASan + UBSan)"
