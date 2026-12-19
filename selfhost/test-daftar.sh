#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"
if [ -f "$here/stage0.c" ] && [ -x "$here/stage0" ]; then
    "$here/build.sh" >/dev/null
    compilers="alir-compiler stage0"
else
    "$here/standalone.sh" >/dev/null
    compilers="build/alir-standalone"
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
failures=0
count=0

run_compiler() {
    compiler="$1" src="$2" out="$3" err="$4"
    if [ "$compiler" = stage0 ]; then
        "$here/stage0" "$src" "$out" 2>"$err"
    else
        "$here/$compiler" "$src" >"$out" 2>"$err"
    fi
}

check_accept() {
    name="$1" expected="$2"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        if ! run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" "$tmp/$name.$tag.cerr"; then
            echo "FAIL $name/$compiler: rejected"; cat "$tmp/$name.$tag.cerr"; failures=$((failures + 1)); continue
        fi
        if ! "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/$name.$tag.c" -o "$tmp/$name.$tag" 2>"$tmp/$name.$tag.gccerr"; then
            echo "FAIL $name/$compiler: C compile"; cat "$tmp/$name.$tag.gccerr"; failures=$((failures + 1)); continue
        fi
        got="$("$tmp/$name.$tag")"
        if [ "$got" != "$expected" ]; then
            echo "FAIL $name/$compiler: expected [$expected], got [$got]"; failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_runtime_reject() {
    name="$1" needle="$2"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        if ! run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" "$tmp/$name.$tag.cerr"; then
            echo "FAIL $name/$compiler: compile rejected"; cat "$tmp/$name.$tag.cerr"; failures=$((failures + 1)); continue
        fi
        if ! "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/$name.$tag.c" -o "$tmp/$name.$tag" 2>"$tmp/$name.$tag.gccerr"; then
            echo "FAIL $name/$compiler: C compile"; cat "$tmp/$name.$tag.gccerr"; failures=$((failures + 1)); continue
        fi
        set +e
        "$tmp/$name.$tag" >"$tmp/$name.$tag.stdout" 2>"$tmp/$name.$tag.stderr"
        rc=$?
        set -e
        if [ "$rc" -eq 0 ] || ! grep -q "$needle" "$tmp/$name.$tag.stderr"; then
            echo "FAIL $name/$compiler: expected rejection containing [$needle], rc=$rc"; cat "$tmp/$name.$tag.stderr"; failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_compile_reject() {
    name="$1"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        set +e
        run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" "$tmp/$name.$tag.cerr"
        rc=$?
        set -e
        if [ "$rc" -eq 0 ]; then
            echo "FAIL $name/$compiler: invalid program accepted"; failures=$((failures + 1))
        elif ! grep -Eqi "expect|type|ptr|daftar|assignment" "$tmp/$name.$tag.cerr"; then
            echo "FAIL $name/$compiler: unclear error"; cat "$tmp/$name.$tag.cerr"; failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_compile_reject "daftar-ptr-confusion" <<'ALIR'
state p: ptr;
p = alok(8);
daftar_dorong(p, 42);
bebas(p);
ALIR

check_compile_reject "ptr-daftar-confusion" <<'ALIR'
state d: daftar_int;
d = daftar_baru();
daftar_dorong(d, 42);
ptr_set(d, 0, 1);
daftar_bebas(d);
ALIR

check_accept "daftar-grow" '10
99
9' <<'ALIR'
state d: daftar_int;
state i: int;
d = daftar_baru();
i = 0;
selama (i < 10) {
    daftar_dorong(d, i);
    i = i + 1;
}
daftar_ubah(d, 3, 99);
cetak(daftar_panjang(d));
cetak(daftar_ambil(d, 3));
cetak(daftar_ambil(d, 9));
daftar_bebas(d);
ALIR

check_accept "daftar-reuse" '1
8' <<'ALIR'
state d: daftar_int;
d = daftar_baru();
daftar_dorong(d, 1);
daftar_bebas(d);
d = daftar_baru();
daftar_dorong(d, 8);
cetak(daftar_panjang(d));
cetak(daftar_ambil(d, 0));
daftar_bebas(d);
ALIR

# ABA known boundary (non-sanitizer): after the handle address is reused by a
# new daftar_baru(), the stale alias d2 proves indistinguishable from d1.
check_accept "daftar-aba-alias-after-reuse" '1
77' <<'ALIR'
state d1: daftar_int;
state d2: daftar_int;
d1 = daftar_baru();
d2 = d1;
daftar_bebas(d1);
d1 = daftar_baru();
daftar_dorong(d1, 77);
cetak(daftar_panjang(d2));
cetak(daftar_ambil(d2, 0));
daftar_bebas(d1);
ALIR

check_runtime_reject "daftar-negative" 'indeks daftar di luar batas' <<'ALIR'
state d: daftar_int;
d = daftar_baru();
daftar_dorong(d, 1);
cetak(daftar_ambil(d, -1));
ALIR

check_runtime_reject "daftar-oob" 'indeks daftar di luar batas' <<'ALIR'
state d: daftar_int;
d = daftar_baru();
cetak(daftar_ubah(d, 0, 5));
ALIR

check_runtime_reject "daftar-double-free" 'daftar_bebas pada daftar kosong' <<'ALIR'
state d: daftar_int;
d = daftar_baru();
daftar_bebas(d);
daftar_bebas(d);
ALIR

check_runtime_reject "daftar-alias-use-after-free" 'daftar sudah dibebaskan' <<'ALIR'
state d1: daftar_int;
state d2: daftar_int;
d1 = daftar_baru();
d2 = d1;
daftar_dorong(d1, 42);
daftar_bebas(d1);
cetak(daftar_panjang(d2));
ALIR

check_runtime_reject "daftar-alias-double-free" 'daftar_bebas pada daftar yang sudah dibebaskan' <<'ALIR'
state d1: daftar_int;
state d2: daftar_int;
d1 = daftar_baru();
d2 = d1;
daftar_bebas(d1);
daftar_bebas(d2);
ALIR

check_runtime_reject "daftar-alias-dorong-freed" 'daftar sudah dibebaskan' <<'ALIR'
state d1: daftar_int;
state d2: daftar_int;
d1 = daftar_baru();
d2 = d1;
daftar_bebas(d1);
daftar_dorong(d2, 7);
ALIR

echo "$count checks, $failures failures"
[ "$failures" -eq 0 ]
