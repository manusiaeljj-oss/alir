#!/usr/bin/env bash
# Fase 3 v3.6: --versi, penguncian ALIR_VERSION, korpus emas, naik-versi-check.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
root="$(cd "$v3/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
case "$alir" in /*) ;; *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;; esac
bin_dir="$(dirname "$alir")"
wrapper="$v3/alir"
ver="$(tr -d '[:space:]' < "$root/VERSION")"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-ver.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM

got="$("$alir" --versi)"
[ "$got" = "alir $ver" ] || { echo "version FAIL alir-v3 --versi: [$got] != [alir $ver]" >&2; exit 1; }
got="$(ALIR_BIN="$alir" "$wrapper" --versi)"
[ "$got" = "alir $ver" ] || { echo "version FAIL alir --versi: [$got] != [alir $ver]" >&2; exit 1; }

proj="$tmp/proj"
mkdir -p "$proj/tests"
printf 'cetak(42);\n' > "$proj/main.alir"
printf 'nama = "p";\nutama = "main.alir";\nuji = "tests";\n' > "$proj/alir.toml"
printf 'cetak(7);\n' > "$proj/tests/t.alir"
printf '7\n' > "$proj/tests/t.expected"

run_case() { # name pin expect_rc expect_out expect_err_substr
    local name="$1" pin="$2" erc="$3" eout="$4" eerr="$5" rc=0 out err
    rm -f "$proj/ALIR_VERSION"
    [ "$pin" = "-" ] || printf '%s\n' "$pin" > "$proj/ALIR_VERSION"
    set +e
    out="$("$wrapper" run "$proj/main.alir" 2> "$tmp/$name.err")"; rc=$?
    set -e
    err="$(cat "$tmp/$name.err")"
    [ "$rc" -eq "$erc" ] || { echo "version FAIL $name rc=$rc want=$erc" >&2; cat "$tmp/$name.err" >&2; exit 1; }
    [ "$out" = "$eout" ] || { echo "version FAIL $name out=[$out]" >&2; exit 1; }
    if [ -n "$eerr" ]; then
        printf '%s' "$err" | grep -qF "$eerr" || { echo "version FAIL $name err=[$err] need [$eerr]" >&2; exit 1; }
    else
        [ -z "$err" ] || { echo "version FAIL $name stderr tak terduga: $err" >&2; exit 1; }
    fi
}
# ALIR_BIN wrapper dipakai lewat ekspor sementara
export ALIR_BIN="$alir"
run_case none "-" 0 42 ""
run_case same "$ver" 0 42 ""
run_case old "3.5.0" 0 42 "alir: peringatan: proyek menargetkan Alir 3.5.0, compiler $ver"
run_case new "99.0.0" 2 "" "ALIR_VERSION meminta 99.0.0"
printf 'rusak\n' > "$proj/ALIR_VERSION"
set +e; "$wrapper" run "$proj/main.alir" > "$tmp/bad.out" 2> "$tmp/bad.err"; rc=$?; set -e
[ "$rc" -eq 2 ] && grep -q "ALIR_VERSION tidak valid" "$tmp/bad.err" || { echo "version FAIL format rusak" >&2; exit 1; }
# --interp juga memeriksa
printf '3.5.0\n' > "$proj/ALIR_VERSION"
out="$("$wrapper" run --interp "$proj/main.alir" 2> "$tmp/ip.err")"
printf '%s' "$(cat "$tmp/ip.err")" | grep -q "peringatan" || { echo "version FAIL interp warning" >&2; exit 1; }
printf '99.0.0\n' > "$proj/ALIR_VERSION"
set +e; "$wrapper" run --interp "$proj/main.alir" > /dev/null 2> "$tmp/ip2.err"; rc=$?; set -e
[ "$rc" -eq 2 ] || { echo "version FAIL interp new rc=$rc" >&2; exit 1; }
# build dan test menghormati pin
printf '3.5.0\n' > "$proj/ALIR_VERSION"
set +e; "$wrapper" build "$proj" > "$tmp/b.out" 2> "$tmp/b.err"; rc=$?; set -e
[ "$rc" -eq 0 ] && grep -q "peringatan" "$tmp/b.err" && [ -x "$(tail -n1 "$tmp/b.out")" ] || { echo "version FAIL build old" >&2; cat "$tmp/b.err" >&2; exit 1; }
printf '99.0.0\n' > "$proj/ALIR_VERSION"
set +e; "$wrapper" build "$proj" > /dev/null 2> "$tmp/b2.err"; rc=$?; set -e
[ "$rc" -eq 2 ] || { echo "version FAIL build new rc=$rc" >&2; exit 1; }
set +e; "$wrapper" test "$proj" > /dev/null 2> "$tmp/t2.err"; rc=$?; set -e
[ "$rc" -eq 2 ] || { echo "version FAIL test new rc=$rc" >&2; exit 1; }
# korpus emas v3.5.0
"$here/compat/run.sh" "$alir" > "$tmp/compat.out"
grep -q "kasus identik" "$tmp/compat.out" || { echo "version FAIL compat" >&2; exit 1; }
# naik-versi-check: compiler sama -> 0; compiler palsu (beda) -> bukan nol
rm -rf "$proj/build"
printf '3.6.0\n' > "$proj/ALIR_VERSION"
"$root/scripts/naik-versi-check.sh" --lama "$alir" --baru "$alir" "$proj" > "$tmp/nv.out"
grep -q "OK" "$tmp/nv.out" || { echo "version FAIL naik-versi-check sama" >&2; exit 1; }
printf '#!/bin/sh\nprintf "int main(void){return 7;}\\n"\n' > "$tmp/fakecc"
chmod +x "$tmp/fakecc"
set +e
"$root/scripts/naik-versi-check.sh" --lama "$tmp/fakecc" --baru "$alir" "$proj" > "$tmp/nv2.out" 2> "$tmp/nv2.err"; rc=$?
set -e
[ "$rc" -ne 0 ] || { echo "version FAIL naik-versi-check palsu dianggap sama" >&2; exit 1; }
echo "version: --versi, ALIR_VERSION, compat, naik-versi-check OK"
