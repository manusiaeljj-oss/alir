#!/usr/bin/env bash
# Fase 2 v3.6: matematika deterministik, cetak/parse, konversi bit f32.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
cc="${CC:-cc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-fmath.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM
. "$here/lib/sanitizer.sh"
san_require_or_exit "$cc" "-fsanitize=undefined,float-divide-by-zero,float-cast-overflow" "float_math"

# --- vektor emas cetak/parse ---
cat > "$tmp/fmt.alir" <<'ALIR'
cetak_teks(float_cetak(0.0));
cetak_teks(float_cetak(-0.0));
cetak_teks(float_cetak(0.1));
cetak_teks(float_cetak(0.30000000000000004));
cetak_teks(float_cetak(1e21));
cetak_teks(float_cetak(5e-324));
cetak_teks(float_cetak(1.7976931348623157e308));
cetak_teks(float_cetak(123456789.125));
cetak_teks(float_cetak_tetap(1.2345, 2));
cetak_teks(float_cetak_tetap(-0.0, 2));
cetak_teks(float_cetak_tetap(2.5, 0));
cetak_teks(float_cetak_tetap(1.0, 17));
jika (float_valid("1.5") && float_valid(".5") && float_valid("1e3") &&
      float_valid("-0.0") && float_valid("1_0.2_5")) { cetak(1); } selain { cetak(0); }
jika (!float_valid("1") && !float_valid("1.") && !float_valid(" 1.5") &&
      !float_valid("1,5") && !float_valid("NaN") && !float_valid("inf") &&
      !float_valid("0x1p2") && !float_valid("1e400") && !float_valid("")) { cetak(1); } selain { cetak(0); }
cetak_teks(float_cetak(float_dari_teks("2.5")));
cetak_teks(float_cetak(float_dari_teks("-0.0")));
ALIR
cat > "$tmp/fmt.expected" <<'EOF'
0.0
-0.0
0.1
0.30000000000000004
1e+21
5e-324
1.7976931348623157e+308
123456789.125
1.23
-0.00
2
1.00000000000000000
1
1
2.5
-0.0
EOF
for flags in "" "--no-unboxed"; do
    "$alir" $flags "$tmp/fmt.alir" > "$tmp/fmt.i"
    "$alir" $flags --emit-c "$tmp/fmt.alir" > "$tmp/fmt.c"
    "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/fmt.c" -o "$tmp/fmt.bin"
    "$tmp/fmt.bin" > "$tmp/fmt.co"
    cmp -s "$tmp/fmt.expected" "$tmp/fmt.i" || { echo "float_math FAIL fmt interp $flags" >&2; diff -u "$tmp/fmt.expected" "$tmp/fmt.i" | head -20 >&2; exit 1; }
    cmp -s "$tmp/fmt.expected" "$tmp/fmt.co" || { echo "float_math FAIL fmt C $flags" >&2; exit 1; }
done
# locale tidak mengubah hasil
if command -v locale >/dev/null 2>&1 && locale -a 2>/dev/null | grep -qi '^de_DE'; then
    LC_ALL=de_DE.UTF-8 "$alir" "$tmp/fmt.alir" > "$tmp/fmt.loc"
    cmp -s "$tmp/fmt.expected" "$tmp/fmt.loc" || { echo "float_math FAIL locale" >&2; exit 1; }
fi

# --- round-trip 10^5 nilai acak (bit-demi-bit) ---
cat > "$tmp/rt.alir" <<'ALIR'
state i: int = 0;
state x: int = 123456789;
state b: int = 0;
state f: float = 0.0;
state t: teks = "";
selama (i < 100000) {
    x = x *% 6364136223846793005 +% 1442695040888963407;
    b = x & 0x7fefffffffffffff;
    jika ((x & 1) == 1) { b = b - 9223372036854775807 - 1; }
    f = float_dari_bit(b);
    t = float_cetak(f);
    jika (float_bit(float_dari_teks(t)) != b) { cetak(i); keluar(1); }
    i = i + 1;
}
cetak(1);
ALIR
"$alir" "$tmp/rt.alir" > "$tmp/rt.i"
"$alir" --emit-c "$tmp/rt.alir" > "$tmp/rt.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/rt.c" -o "$tmp/rt.bin"
"$tmp/rt.bin" > "$tmp/rt.co"
[ "$(cat "$tmp/rt.i")" = "1" ] && [ "$(cat "$tmp/rt.co")" = "1" ] || { echo "float_math FAIL roundtrip 1e5" >&2; exit 1; }

# --- matematika: vektor acuan Python, interp == C bit-demi-bit ---
python3 - "$tmp" <<'PY'
import math, struct, sys
from pathlib import Path
tmp = Path(sys.argv[1])
def fb(v): return struct.unpack('<q', struct.pack('<d', v))[0]
cases = []
def add(name, expr, val, exact, tol=1e-12):
    cases.append((name, expr, val, exact, tol))
# eksak
for x in ["0.0", "-0.0", "2.0", "0.25", "1e300", "5e-324"]:
    add("sqrt"+x, "akar(%s)" % x, math.sqrt(float(x)), True)
for x in ["-3.5", "-0.0", "0.0", "1e300"]:
    add("abs"+x, "mutlak(%s)" % x, abs(float(x)), True)
for fn, pyfn in [("lantai", math.floor), ("langit", math.ceil), ("potong", math.trunc)]:
    for x in ["-2.7", "-0.5", "0.5", "2.7", "1e20", "-1e20", "-0.0"]:
        v = float(x)
        r = float(pyfn(v))
        if r == 0.0 and math.copysign(1.0, v) < 0: r = -0.0
        add(fn+x, "%s(%s)" % (fn, x), r, True)
for a, b in [("7.5","2.0"),("-7.5","2.0"),("7.5","-2.0"),("1e20","3.0"),("5e-324","2.0"),("-0.0","2.0")]:
    add("fmod"+a+b, "sisa(%s, %s)" % (a, b), math.fmod(float(a), float(b)), True)
for a, b, r in [("2.0","3.0",2.0),("-1.0","0.0",-1.0),("0.1","-0.2",-0.2)]:
    add("min"+a+b, "min_f(%s, %s)" % (a, b), min(float(a), float(b)), True)
    add("max"+a+b, "maks_f(%s, %s)" % (a, b), max(float(a), float(b)), True)
for a, b, r in [("2.0","10.0",1024.0),("2.0","-3.0",0.125),("-2.0","3.0",-8.0),("-2.0","2.0",4.0),("0.0","0.0",1.0),("0.0","2.0",0.0)]:
    add("pow"+a+b, "pangkat(%s, %s)" % (a, b), r, True)
# transendental (toleransi)
for x in ["0.0","0.5","1.0","-1.0","3.141592653589793","10.0","1000.0","-1000.0"]:
    v=float(x); tol=1e-11 if abs(v)>=1000 else 1e-12
    add("sin"+x, "sin(%s)"%x, math.sin(v), False, tol)
    add("cos"+x, "cos(%s)"%x, math.cos(v), False, tol)
for y, x in [("1.0","1.0"),("1.0","-1.0"),("-1.0","1.0"),("-1.0","-1.0"),("0.0","1.0"),("1.0","0.0"),("0.0","0.0")]:
    add("atan2"+y+x, "atan2(%s, %s)"%(y,x), math.atan2(float(y),float(x)), False, 1e-12)
for x in ["0.0","1.0","-1.0","10.0","-20.0","700.0","-700.0"]:
    add("exp"+x, "eksp(%s)"%x, math.exp(float(x)), False, 1e-12)
for x in ["1.0","2.0","10.0","0.5","1e-8","1e8","1e300"]:
    add("log"+x, "log(%s)"%x, math.log(float(x)), False, 1e-12)
for a,b in [("1.5","2.5"),("9.0","0.5"),("10.0","0.3"),("0.1","3.0")]:
    add("powg"+a+b, "pangkat(%s, %s)"%(a,b), math.pow(float(a),float(b)), False, 1e-12)
# f32 bit
f32vals = ["0.0","-0.0","1.5","-1.5","3.4028234663852886e38","1e-45","1.4e-45","0.1","1e-30","16777216.0"]
lines=[]
expected=[]
for name, expr, val, exact, tol in cases:
    lines.append('cetak(float_bit(%s));' % expr)
    expected.append((name, fb(val), exact, tol))
for x in f32vals:
    lines.append('cetak(f32_bit(%s));' % x)
    expected.append(("f32bit"+x, struct.unpack('>I', struct.pack('>f', float(x)))[0], True, 0))
for b in [0, 0x3f800000, 0xbf800000, 0x00000001, 0x7f7fffff, 0x3fc00000]:
    lines.append('cetak(float_bit(f32_dari_bit(%d)));' % b)
    v = struct.unpack('>f', struct.pack('>I', b))[0]
    expected.append(("f32from%d"%b, fb(float(v)), True, 0))
(tmp/"math.alir").write_text("\n".join(lines)+"\n")
import json
(tmp/"math.meta").write_text(json.dumps(expected))
PY
"$alir" "$tmp/math.alir" > "$tmp/math.i"
"$alir" --no-opt "$tmp/math.alir" > "$tmp/math.ino"
"$alir" --emit-c "$tmp/math.alir" > "$tmp/math.c"
"$alir" --no-opt --emit-c "$tmp/math.alir" > "$tmp/math.n.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off "$tmp/math.c" -o "$tmp/math.bin"
"$cc" -std=c11 -O0 -Wall -Wextra -Werror -ffp-contract=off "$tmp/math.n.c" -o "$tmp/math.nbin"
"$tmp/math.bin" > "$tmp/math.co"
"$tmp/math.nbin" > "$tmp/math.cno"
cmp -s "$tmp/math.i" "$tmp/math.ino" || { echo "float_math FAIL opt/no-opt interp" >&2; exit 1; }
cmp -s "$tmp/math.i" "$tmp/math.co" || { echo "float_math FAIL interp!=C" >&2; diff -u "$tmp/math.i" "$tmp/math.co" | head -20 >&2; exit 1; }
cmp -s "$tmp/math.i" "$tmp/math.cno" || { echo "float_math FAIL O0/O2 C" >&2; exit 1; }
python3 - "$tmp" <<'PY'
import struct, sys, json, math
from pathlib import Path
tmp=Path(sys.argv[1])
lines=tmp.joinpath("math.i").read_text().splitlines()
meta=json.loads(tmp.joinpath("math.meta").read_text())
assert len(lines)==len(meta),(len(lines),len(meta))
for line,(name,exp,exact,tol) in zip(lines,meta):
    if name.startswith("f32bit") and not name.startswith("f32from"):
        got=int(line)
        if got!=exp:
            print("float_math FAIL",name,got,hex(got),exp,hex(exp),file=sys.stderr); sys.exit(1)
        continue
    got=int(line)
    if name.startswith("f32from"):
        if got!=exp:
            print("float_math FAIL",name,got,exp,file=sys.stderr); sys.exit(1)
        continue
    gv=struct.unpack('<d',struct.pack('<q',got))[0]
    ev=struct.unpack('<d',struct.pack('<q',exp))[0]
    if exact:
        if got!=exp and not (math.isnan(gv) and math.isnan(ev)):
            print("float_math FAIL exact",name,gv,ev,file=sys.stderr); sys.exit(1)
    else:
        err=abs(gv-ev); rel=err/(abs(ev) if ev!=0 else 1.0)
        if not (err<=tol or rel<=tol):
            print("float_math FAIL",name,gv,ev,"err",err,"rel",rel,file=sys.stderr); sys.exit(1)
PY

# --- panic domain/format/parse/bit + unchecked UBSan ---
check_panic() {
    local tag="$1" body="$2" code="$3" ir cr
    printf '%s\n' "$body" > "$tmp/$tag.alir"
    set +e
    "$alir" "$tmp/$tag.alir" > "$tmp/$tag.io" 2> "$tmp/$tag.ie"; ir=$?
    "$alir" --emit-c "$tmp/$tag.alir" > "$tmp/$tag.c" 2>/dev/null
    "$cc" -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined,float-divide-by-zero,float-cast-overflow "$tmp/$tag.c" -o "$tmp/$tag.bin" 2>"$tmp/$tag.gcc"
    [ -x "$tmp/$tag.bin" ] && "$tmp/$tag.bin" > "$tmp/$tag.co" 2> "$tmp/$tag.ce"; cr=$?
    set -e
    [ "$ir" -eq 70 ] && [ "$cr" -eq 70 ] || { echo "float_math FAIL panic $tag rc=$ir/$cr" >&2; exit 1; }
    grep -q "panic \[$code\]" "$tmp/$tag.ie" && grep -q "panic \[$code\]" "$tmp/$tag.ce" || { echo "float_math FAIL panic $tag kode" >&2; cat "$tmp/$tag.ie" "$tmp/$tag.ce" >&2; exit 1; }
    [ ! -s "$tmp/$tag.ce" ] || grep -q "panic" "$tmp/$tag.ce" || { echo "float_math FAIL sanitizer $tag" >&2; cat "$tmp/$tag.ce" >&2; exit 1; }
}
check_panic sqrtneg 'cetak(float_bit(akar(-1.0)));' argumen
check_panic log0 'cetak(float_bit(log(0.0)));' argumen
check_panic logneg 'cetak(float_bit(log(-1.0)));' argumen
check_panic powdom 'cetak(float_bit(pangkat(-2.0, 0.5)));' argumen
check_panic fmod0 'cetak(float_bit(sisa(1.0, 0.0)));' bagi-nol
check_panic expovf 'cetak(float_bit(eksp(1000.0)));' overflow
check_panic powovf 'cetak(float_bit(pangkat(10.0, 1000.0)));' overflow
check_panic digitbad 'cetak_teks(float_cetak_tetap(1.0, 18));' argumen
check_panic parsed 'cetak(float_bit(float_dari_teks("nope")));' argumen
check_panic parseovf 'cetak(float_bit(float_dari_teks("1e400")));' argumen
check_panic frombitinf 'cetak(float_bit(float_dari_bit(9218868437227405312)));' argumen
check_panic f32ovf 'cetak(f32_bit(1e39));' overflow
check_panic f32inf 'cetak(float_bit(f32_dari_bit(0x7f800000)));' argumen
cat > "$tmp/ucm.alir" <<'ALIR'
unchecked "math raw" {
    cetak(float_bit(akar(-1.0)));
    cetak(float_bit(log(0.0)));
    cetak(float_bit(log(-1.0)));
    cetak(float_bit(sisa(1.0, 0.0)));
    cetak(float_bit(eksp(1000.0)));
    cetak(float_bit(pangkat(-2.0, 0.5)));
    cetak(float_bit(float_dari_bit(9218868437227405312)));
    cetak_teks(float_cetak(float_dari_teks("1e400")));
    cetak(f32_bit(1e39));
    cetak(float_bit(f32_dari_bit(0x7f800000)));
}
ALIR
"$alir" "$tmp/ucm.alir" > "$tmp/ucm.i"
"$alir" --emit-c "$tmp/ucm.alir" > "$tmp/ucm.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined,float-divide-by-zero,float-cast-overflow "$tmp/ucm.c" -o "$tmp/ucm.bin"
"$tmp/ucm.bin" > "$tmp/ucm.co" 2> "$tmp/ucm.ce"
cmp -s "$tmp/ucm.i" "$tmp/ucm.co" || { echo "float_math FAIL unchecked interp!=C" >&2; exit 1; }
[ ! -s "$tmp/ucm.ce" ] || { echo "float_math FAIL unchecked sanitizer" >&2; cat "$tmp/ucm.ce" >&2; exit 1; }
echo "float_math: format, parse, roundtrip 1e5, math, bit f32, panic, unchecked OK"
