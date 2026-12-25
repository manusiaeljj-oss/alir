#!/usr/bin/env bash
# Fase 1 v3.6: tipe float inti — grid bit-demi-bit, panic, literal, storage,
# unchecked UBSan, optimizer hidup/mati, interpreter vs C.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
cc="${CC:-cc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-flt.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM
. "$here/lib/sanitizer.sh"
san_require_or_exit "$cc" "-fsanitize=undefined,float-divide-by-zero,float-cast-overflow" "float_core"

# --- Grid nilai tepi x operator (pasangan aman, vektor acuan bit Python) ---
python3 - "$tmp" <<'PY'
import math, struct, sys
from pathlib import Path
tmp = Path(sys.argv[1])
vals = ["0.0", "-0.0", "5e-324", "1.0", "-1.0", "0.1", "0.2",
        "9007199254740992.0", "9007199254740994.0",
        "1.7976931348623157e308", "1e308", "-1e308"]
vf = [float(v) for v in vals]
def bits(v):
    return struct.unpack('<q', struct.pack('<d', v))[0]
lines = ["fungsi tampil(x: float) -> kosong { cetak(float_bit(x)); }"]
lines.append("state v: float[%d] = {%s};" % (len(vals), ", ".join(vals)))
exp = []
# negasi
lines.append("state i: int = 0;")
lines.append("selama (i < %d) { tampil(-v[i]); i = i + 1; }" % len(vals))
for v in vf:
    exp.append(str(bits(-v)))
# perbandingan semua pasangan
lines.append("i = 0;\nstate j: int = 0;\nstate k: int = 0;")
lines.append("selama (i < %d) { j = 0; selama (j < %d) {" % (len(vals), len(vals)))
for sym in ("==", "!=", "<", "<=", ">", ">="):
    lines.append("    jika (v[i] %s v[j]) { cetak(1); } selain { cetak(0); }" % sym)
lines.append("    j = j + 1; } i = i + 1; }")
for a in vf:
    for b in vf:
        for sym in ("==", "!=", "<", "<=", ">", ">="):
            if sym == "==": r = a == b
            elif sym == "!=": r = a != b
            elif sym == "<": r = a < b
            elif sym == "<=": r = a <= b
            elif sym == ">": r = a > b
            else: r = a >= b
            exp.append("1" if r else "0")
# aritmetika pasangan aman
for op, sym in (("add", "+"), ("sub", "-"), ("mul", "*"), ("div", "/")):
    ai, aj = [], []
    for i, a in enumerate(vf):
        for j, b in enumerate(vf):
            if op == "div" and b == 0.0: continue
            try: r = a + b if op == "add" else a - b if op == "sub" else a * b if op == "mul" else a / b
            except Exception: continue
            if not math.isfinite(r): continue
            ai.append(i); aj.append(j); exp.append(str(bits(r)))
    if not ai: continue
    lines.append("state ai_%s: int[%d] = {%s};" % (op, len(ai), ", ".join(map(str, ai))))
    lines.append("state aj_%s: int[%d] = {%s};" % (op, len(aj), ", ".join(map(str, aj))))
    lines.append("k = 0; selama (k < %d) { tampil(v[ai_%s[k]] %s v[aj_%s[k]]); k = k + 1; }" % (len(ai), op, sym, op))
(tmp / "grid.alir").write_text("\n".join(lines) + "\n")
(tmp / "grid.expected").write_text("\n".join(exp) + "\n")
PY
"$alir" "$tmp/grid.alir" > "$tmp/grid.i" 2> "$tmp/grid.ie"
"$alir" --no-opt "$tmp/grid.alir" > "$tmp/grid.ino" 2> "$tmp/grid.inoe"
"$alir" --emit-c "$tmp/grid.alir" > "$tmp/grid.c"
"$alir" --no-opt --emit-c "$tmp/grid.alir" > "$tmp/grid.n.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off "$tmp/grid.c" -o "$tmp/grid.bin"
"$cc" -std=c11 -O0 -Wall -Wextra -Werror -ffp-contract=off "$tmp/grid.n.c" -o "$tmp/grid.nbin"
"$tmp/grid.bin" > "$tmp/grid.co" 2> "$tmp/grid.ce"
"$tmp/grid.nbin" > "$tmp/grid.cno" 2> "$tmp/grid.cne"
for f in grid.ino grid.co grid.cno; do
    cmp -s "$tmp/grid.expected" "$tmp/$f" || { echo "float_core FAIL grid $f != expected" >&2; diff -u "$tmp/grid.expected" "$tmp/$f" | head -10 >&2; exit 1; }
done
[ ! -s "$tmp/grid.ie" ] && [ ! -s "$tmp/grid.ce" ] && [ ! -s "$tmp/grid.cne" ] || { echo "float_core FAIL grid stderr" >&2; exit 1; }

# --- ke_int tepi, literal, konversi dasar ---
cat > "$tmp/ki.alir" <<'ALIR'
cetak(ke_int(0.0));
cetak(ke_int(-0.0));
cetak(ke_int(0.9999999999999999));
cetak(ke_int(-0.9999999999999999));
cetak(ke_int(1.9));
cetak(ke_int(-1.9));
cetak(ke_int(4503599627370496.5));
cetak(ke_int(9223372036854774784.0));
cetak(ke_int(-9223372036854775808.0));
cetak(float_bit(ke_float(42)));
cetak(float_bit(ke_float(-1)));
cetak(float_bit(-0.0));
cetak(float_bit(2e-3));
cetak(float_bit(0.25));
cetak(float_bit(1_0.2_5));
cetak(float_bit(1e21));
cetak(float_bit(5e-324));
cetak(float_bit(1.7976931348623157e308));
cetak(float_bit(123456789.125));
ALIR
python3 - "$tmp/ki.expected" <<'PY'
import struct, sys
from pathlib import Path
def b(v): return str(struct.unpack('<q', struct.pack('<d', v))[0])
out = ["0","0","0","0","1","-1","4503599627370496","9223372036854774784","-9223372036854775808",
       b(42.0), b(-1.0), b(-0.0), b(2e-3), b(0.25), b(10.25), b(1e21), b(5e-324),
       b(1.7976931348623157e308), b(123456789.125)]
Path(sys.argv[1]).write_text("\n".join(out) + "\n")
PY
for f in "" "--no-unboxed"; do
    "$alir" $f "$tmp/ki.alir" > "$tmp/ki.i"
    "$alir" $f --emit-c "$tmp/ki.alir" > "$tmp/ki.c"
    "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/ki.c" -o "$tmp/ki.bin"
    "$tmp/ki.bin" > "$tmp/ki.co"
    cmp -s "$tmp/ki.expected" "$tmp/ki.i" || { echo "float_core FAIL ki interp $f" >&2; diff -u "$tmp/ki.expected" "$tmp/ki.i" | head -20 >&2; exit 1; }
    cmp -s "$tmp/ki.expected" "$tmp/ki.co" || { echo "float_core FAIL ki C $f" >&2; exit 1; }
done

# --- panic: kode dan keputusan identik interp vs C, bebas UBSan ---
check_panic() { # tag expr code
    local tag="$1" expr="$2" code="$3" ir cr
    case "$expr" in
        ke_int*) printf 'cetak(%s);\n' "$expr" > "$tmp/$tag.alir" ;;
        *) printf 'cetak(float_bit(%s));\n' "$expr" > "$tmp/$tag.alir" ;;
    esac
    set +e
    "$alir" "$tmp/$tag.alir" > "$tmp/$tag.io" 2> "$tmp/$tag.ie"; ir=$?
    "$alir" --emit-c "$tmp/$tag.alir" > "$tmp/$tag.c" 2>/dev/null
    "$cc" -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined,float-divide-by-zero,float-cast-overflow "$tmp/$tag.c" -o "$tmp/$tag.bin" 2>"$tmp/$tag.gcc"
    [ -x "$tmp/$tag.bin" ] && "$tmp/$tag.bin" > "$tmp/$tag.co" 2> "$tmp/$tag.ce"; cr=$?
    set -e
    if [ "$ir" -ne 70 ] || [ "$cr" -ne 70 ]; then
        echo "float_core FAIL panic $tag rc interp=$ir C=$cr" >&2; cat "$tmp/$tag.ie" "$tmp/$tag.ce" >&2; exit 1
    fi
    grep -q "panic \[$code\]" "$tmp/$tag.ie" || { echo "float_core FAIL panic $tag kode interp" >&2; cat "$tmp/$tag.ie" >&2; exit 1; }
    grep -q "panic \[$code\]" "$tmp/$tag.ce" || { echo "float_core FAIL panic $tag kode C" >&2; cat "$tmp/$tag.ce" >&2; exit 1; }
    [ ! -s "$tmp/$tag.ce" ] || grep -q "panic" "$tmp/$tag.ce" || { echo "float_core FAIL panic $tag sanitizer" >&2; cat "$tmp/$tag.ce" >&2; exit 1; }
}
check_panic div0 '1.0 / 0.0' bagi-nol
check_panic div0b '0.0 / 0.0' bagi-nol
check_panic div0c '1.0 / -0.0' bagi-nol
check_panic ovf_mul '1e308 * 10.0' overflow
check_panic ovf_add '1e308 + 1e308' overflow
check_panic ovf_sub '-1e308 - 1e308' overflow
check_panic ki_hi 'ke_int(9223372036854775808.0)' rentang
check_panic ki_lo 'ke_int(-1e20)' rentang
# literal tidak valid / overflow
for pair in ".5:E2008" "1.:E2007" "1e:E1005" "1e400:E2020" "-1e400:E2020"; do
    lit="${pair%%:*}"; code="${pair##*:}"
    printf 'cetak(float_bit(%s));\n' "$lit" > "$tmp/lit.alir"
    set +e; "$alir" "$tmp/lit.alir" > /dev/null 2> "$tmp/lit.err"; rc=$?; set -e
    [ "$rc" -eq 1 ] && grep -q "$code" "$tmp/lit.err" || { echo "float_core FAIL literal $lit (rc=$rc)" >&2; cat "$tmp/lit.err" >&2; exit 1; }
done

# --- unchecked: bebas UBSan, hasil ditentukan ---
cat > "$tmp/uc.alir" <<'ALIR'
state z: float = 0.0;
unchecked "float raw" {
    cetak(float_bit(1.0 / z));
    cetak(float_bit(0.0 / z));
    cetak(float_bit(1e308 * 10.0));
    cetak(ke_int(1e20));
    cetak(ke_int(-1e20));
    cetak(float_bit(float_dari_bit(9223372036854775807)));
}
ALIR
"$alir" "$tmp/uc.alir" > "$tmp/uc.i" 2> "$tmp/uc.ie"
"$alir" --emit-c "$tmp/uc.alir" > "$tmp/uc.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined,float-divide-by-zero,float-cast-overflow "$tmp/uc.c" -o "$tmp/uc.bin"
"$tmp/uc.bin" > "$tmp/uc.co" 2> "$tmp/uc.ce"
cmp -s "$tmp/uc.i" "$tmp/uc.co" || { echo "float_core FAIL unchecked interp!=C" >&2; exit 1; }
[ ! -s "$tmp/uc.ce" ] || { echo "float_core FAIL unchecked sanitizer" >&2; cat "$tmp/uc.ce" >&2; exit 1; }

# --- penyimpanan struct/array/slice/nilai C + frame watermark ---
cat > "$tmp/st.alir" <<'ALIR'
struktur Titik { x: float; y: float; }
fungsi jumlah(t: Titik) -> float {
    state a: float[3] = {t.x, t.y, 0.5};
    a[2] = a[0] + a[1];
    kembali a[2];
}
fungsi total_slice(xs: float[]) -> float {
    state i: int = 0;
    state s: float = 0.0;
    selama (i < panjang(xs)) { s += xs[i]; i += 1; }
    kembali s;
}
fungsi f(n: int) -> float {
    state t: Titik = {ke_float(n), 0.25};
    kembali jumlah(t);
}
state t: Titik = {1.5, 2.5};
cetak(float_bit(jumlah(t)));
state arr: float[4] = {0.1, 0.2, 0.3, 0.4};
cetak(float_bit(total_slice(arr)));
cetak(float_bit(f(3)));
cetak(float_bit(f(4)));
ALIR
"$alir" "$tmp/st.alir" > "$tmp/st.i"
for flags in "" "--no-unboxed" "--no-frame-rewind" "--poison-rewind"; do
    "$alir" $flags --emit-c "$tmp/st.alir" > "$tmp/st.c"
    "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/st.c" -o "$tmp/st.bin"
    "$tmp/st.bin" > "$tmp/st.co"
    cmp -s "$tmp/st.i" "$tmp/st.co" || { echo "float_core FAIL storage flags[$flags]" >&2; exit 1; }
done
echo "float_core: grid, ke_int, panic, literal, unchecked, storage OK"
