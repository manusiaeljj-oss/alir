#!/usr/bin/env bash
# Grid operator bit v3.5: interpreter vs C, optimizer hidup/mati, panic, UBSan.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
cc="${CC:-cc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-bitops.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM
. "$here/lib/sanitizer.sh"
san_require_or_exit "$cc" "-fsanitize=undefined,shift" "bitops"

run_one() { # tag src expect_panic
    local tag="$1" src="$2" panic="$3" rc
    "$alir" "$src" > "$tmp/$tag.io" 2> "$tmp/$tag.ie" || rc=$?
    "$alir" --no-opt "$src" > "$tmp/$tag.ino" 2> "$tmp/$tag.ine" || rc2=$?
    "$alir" --emit-c "$src" > "$tmp/$tag.c" 2> "$tmp/$tag.ce"
    "$alir" --no-opt --emit-c "$src" > "$tmp/$tag.n.c" 2> "$tmp/$tag.nce"
    "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/$tag.c" -o "$tmp/$tag.bin"
    "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/$tag.n.c" -o "$tmp/$tag.nbin"
    "$tmp/$tag.bin" > "$tmp/$tag.co" 2> "$tmp/$tag.cerr" || true
    "$tmp/$tag.nbin" > "$tmp/$tag.cno" 2> "$tmp/$tag.cnerr" || true
    # Kode keluar dibandingkan lewat rerun karena `|| true` di atas.
    local ri=0 rn=0 rc1=0 rc2=0
    "$alir" "$src" >/dev/null 2>&1 || ri=$?
    "$alir" --no-opt "$src" >/dev/null 2>&1 || rn=$?
    "$tmp/$tag.bin" >/dev/null 2>&1 || rc1=$?
    "$tmp/$tag.nbin" >/dev/null 2>&1 || rc2=$?
    if [ "$ri" != "$rn" ] || [ "$ri" != "$rc1" ] || [ "$ri" != "$rc2" ]; then
        echo "bitops FAIL kode keluar $tag: i=$ri ino=$rn c=$rc1 cno=$rc2" >&2
        return 1
    fi
    if [ "$panic" = 1 ]; then
        [ "$ri" -eq 70 ] || { echo "bitops FAIL $tag tidak panic" >&2; return 1; }
        grep -q "panic \[rentang\]" "$tmp/$tag.ie" || { echo "bitops FAIL $tag pesan interp" >&2; return 1; }
        grep -q "panic \[rentang\]" "$tmp/$tag.cerr" || { echo "bitops FAIL $tag pesan C" >&2; return 1; }
    else
        [ "$ri" -eq 0 ] || { echo "bitops FAIL $tag rc=$ri" >&2; head -5 "$tmp/$tag.ie" >&2; return 1; }
        cmp -s "$tmp/$tag.io" "$tmp/$tag.ino" || { echo "bitops FAIL $tag io!=ino" >&2; return 1; }
        cmp -s "$tmp/$tag.io" "$tmp/$tag.co" || { echo "bitops FAIL $tag io!=co" >&2; return 1; }
        cmp -s "$tmp/$tag.io" "$tmp/$tag.cno" || { echo "bitops FAIL $tag io!=cno" >&2; return 1; }
    fi
    return 0
}

# Grid nilai tepi x cacah valid; tiga operator geser sekaligus.
for cnt in 0 1 31 32 62 63; do
    cat > "$tmp/v$cnt.alir" <<ALIR
fungsi tampil(v: int, n: int) -> kosong {
    cetak(v << n);
    cetak(v >> n);
    cetak(v >>> n);
}
state vals: int[6] = {0 - 9223372036854775807 - 1, -1, 0, 1, 9223372036854775807, 0 - 6148914691236517206};
state i: int = 0;
selama (i < 6) {
    tampil(vals[i], $cnt);
    i = i + 1;
}
ALIR
    run_one "v$cnt" "$tmp/v$cnt.alir" 0 || exit 1
done

# Cacah tidak valid: -1, 64, besar; tiap operator harus panic rentang.
for cnt in -1 64 1000000; do
    for op in '<<' '>>' '>>>'; do
        cat > "$tmp/p.alir" <<ALIR
cetak(1 $op ($cnt));
ALIR
        run_one "p_${cnt}_$(echo "$op" | tr '<>' 'lr')" "$tmp/p.alir" 1 || exit 1
    done
done

# unchecked: cacah dimatikan memakai n & 63; C harus bebas UB di UBSan.
cat > "$tmp/uc.alir" <<'ALIR'
state x: int = -1;
state n: int = 64;
unchecked "geser bit" {
    cetak(x << 64);
    cetak(x >> n);
    cetak(x >>> 65);
    cetak(x << (0 - 1));
}
ALIR
run_one uc "$tmp/uc.alir" 0 || exit 1
"$alir" --emit-c "$tmp/uc.alir" > "$tmp/uc.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined,shift "$tmp/uc.c" -o "$tmp/uc.san"
"$tmp/uc.san" > "$tmp/uc.san.out" 2> "$tmp/uc.san.err"
cmp -s "$tmp/uc.san.out" "$tmp/uc.io" || { echo "bitops FAIL UBSan unchecked" >&2; exit 1; }
[ ! -s "$tmp/uc.san.err" ] || { echo "bitops FAIL UBSan stderr" >&2; cat "$tmp/uc.san.err" >&2; exit 1; }

# Program fixed: UBSan + round-trip alir fmt.
"$alir" --emit-c "$v3/tests/programs/bitops.alir" > "$tmp/bo.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined,shift "$tmp/bo.c" -o "$tmp/bo.san"
"$tmp/bo.san" > "$tmp/bo.out" 2> "$tmp/bo.err"
cmp -s "$tmp/bo.out" "$v3/tests/programs/bitops.expected" || { echo "bitops FAIL fixed output" >&2; exit 1; }
[ ! -s "$tmp/bo.err" ] || { echo "bitops FAIL fixed UBSan" >&2; cat "$tmp/bo.err" >&2; exit 1; }
cp "$v3/tests/programs/bitops.alir" "$tmp/fmt.alir"
ALIR_BIN="$alir" "$v3/alir" fmt "$tmp/fmt.alir" >/dev/null 2>"$tmp/fmt.err" || { echo "bitops FAIL fmt" >&2; exit 1; }
"$alir" "$tmp/fmt.alir" > "$tmp/fmt.out"
cmp -s "$tmp/fmt.out" "$v3/tests/programs/bitops.expected" || { echo "bitops FAIL fmt merusak output" >&2; exit 1; }

# Presedensi dan wajib kurung.
cat > "$tmp/prec.alir" <<'ALIR'
state a: int = 6;
state b: int = 3;
state c: int = 2;
jika (a & b == c) { cetak(1); } selain { cetak(0); }
jika (a | b == 3) { cetak(1); } selain { cetak(0); }
cetak(a + b << 1);
cetak((a & b) | 4);
cetak((1 << 2) << 1);
ALIR
run_one prec "$tmp/prec.alir" 0 || exit 1
printf 'state x: int = 1;\ncetak(x | 2 & 3);\n' > "$tmp/e1.alir"
printf 'state x: int = 1;\ncetak(1 << 2 << 3);\n' > "$tmp/e2.alir"
if "$alir" "$tmp/e1.alir" >/dev/null 2>"$tmp/e1.err"; then
    echo "bitops FAIL campuran bit tanpa kurung diterima" >&2; exit 1
fi
grep -q "E2012" "$tmp/e1.err" || { echo "bitops FAIL kode E2012" >&2; exit 1; }
if "$alir" "$tmp/e2.alir" >/dev/null 2>"$tmp/e2.err"; then
    echo "bitops FAIL rantai geser tanpa kurung diterima" >&2; exit 1
fi
grep -q "E2013" "$tmp/e2.err" || { echo "bitops FAIL kode E2013" >&2; exit 1; }

# Optimizer: buf[i & 255] menghapus chk_bounds dengan bukti [0,255];
# chk_shift dengan cacah konstan dieliminasi.
cat > "$tmp/opt.alir" <<'ALIR'
fungsi f(i: int, x: int) -> int {
    state buf: int[256];
    state k: int = 3;
    buf[i & 255] = x << k;
    kembali buf[0];
}
cetak(f(300, 7));
ALIR
"$alir" --explain-checks "$tmp/opt.alir" > "$tmp/opt.ex" 2>"$tmp/opt.err"
grep -q "chk_bounds dieliminasi bukti=\[0,255\]" "$tmp/opt.ex" || { echo "bitops FAIL bukti chk_bounds" >&2; cat "$tmp/opt.ex" >&2; exit 1; }
grep -q "chk_shift dieliminasi bukti=\[3,3\]" "$tmp/opt.ex" || { echo "bitops FAIL bukti chk_shift" >&2; cat "$tmp/opt.ex" >&2; exit 1; }
echo "bitops: grid, panic, UBSan, presedensi, optimizer OK"
