#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

src="$tmp/eval-order.flow"
cat > "$src" <<'ALIR'
enum W { A, B, C }
struktur P { x: int; y: int; w: W; t: teks; }
state urut: int = 0;
state g: int = 5;

fungsi s(v: int, tag: int) -> int {
    urut = urut * 100 + tag;
    kembali v;
}
fungsi bs(v: bool, tag: int) -> bool {
    urut = urut * 100 + tag;
    kembali v;
}
fungsi ts(v: teks, tag: int) -> teks {
    urut = urut * 100 + tag;
    kembali v;
}
fungsi ws(v: W, tag: int) -> W {
    urut = urut * 100 + tag;
    kembali v;
}
fungsi ps(v: ptr, tag: int) -> ptr {
    urut = urut * 100 + tag;
    kembali v;
}
fungsi ds(v: daftar_int, tag: int) -> daftar_int {
    urut = urut * 100 + tag;
    kembali v;
}
fungsi mk(a: int, tag: int) -> P {
    urut = urut * 100 + tag;
    state p: P;
    p.x = a;
    p.y = a + 1;
    p.w = B;
    p.t = "z";
    kembali p;
}
fungsi pakai(p: P, b: int) -> int {
    urut = urut * 100 + 9;
    kembali p.x + p.y + b;
}
fungsi ubah() -> int {
    g = g + 1;
    kembali g;
}
fungsi b2i(b: bool) -> int { jika (b) { kembali 1; } kembali 0; }
fungsi cek(id: int, a: int, h: int) -> int {
    jika (a != h) {
        cetak(id);
        cetak(a);
        cetak(h);
    }
    kembali 0;
}
fungsi utama() -> int {
    state p: ptr;
    state q: ptr;
    state d: daftar_int;
    state e: daftar_int;
    state a: int[4] = {65, 66, 67, 68};
    state out: teks;
    p = alok(4);
    q = alok(4);
    d = daftar_baru();
    e = daftar_baru();

    urut = 0;
    cek(1, b2i(s(1, 1) < s(2, 2)), 1);
    cek(2, urut, 102);
    urut = 0;
    cek(3, b2i(s(2, 1) > s(1, 2)), 1);
    cek(4, urut, 102);
    urut = 0;
    cek(5, b2i(s(1, 1) <= s(1, 2)), 1);
    cek(6, urut, 102);
    urut = 0;
    cek(7, b2i(s(2, 1) >= s(1, 2)), 1);
    cek(8, urut, 102);

    urut = 0;
    cek(9, b2i(s(1, 1) == s(1, 2)), 1);
    cek(10, urut, 102);
    urut = 0;
    cek(11, b2i(s(1, 1) != s(2, 2)), 1);
    cek(12, urut, 102);

    urut = 0;
    cek(13, b2i(ts("ab", 1) != ts("ab", 2)), 0);
    cek(14, urut, 102);
    urut = 0;
    cek(15, b2i(ts("ab", 1) == ts("ac", 2)), 0);
    cek(16, urut, 102);

    urut = 0;
    cek(17, b2i(bs(benar, 1) == bs(salah, 2)), 0);
    cek(18, urut, 102);
    urut = 0;
    cek(19, b2i(bs(benar, 1) != bs(salah, 2)), 1);
    cek(20, urut, 102);
    urut = 0;
    cek(21, b2i(bs(benar, 1) == bs(benar, 2) == bs(salah, 3)), 0);
    cek(22, urut, 10203);

    urut = 0;
    cek(23, b2i(ws(A, 1) == ws(A, 2)), 1);
    cek(24, urut, 102);
    urut = 0;
    cek(25, b2i(ws(A, 1) != ws(B, 2)), 1);
    cek(26, urut, 102);

    urut = 0;
    cek(27, b2i(ps(p, 1) == ps(p, 2)), 1);
    cek(28, urut, 102);
    urut = 0;
    cek(29, b2i(ps(p, 1) != ps(q, 2)), 1);
    cek(30, urut, 102);

    urut = 0;
    cek(31, b2i(ds(d, 1) == ds(d, 2)), 1);
    cek(32, urut, 102);
    urut = 0;
    cek(33, b2i(ds(d, 1) != ds(e, 2)), 1);
    cek(34, urut, 102);

    urut = 0;
    cek(35, s(g, 1) * 100 + ubah(), 506);
    cek(36, urut, 1);
    g = 5;

    urut = 0;
    cek(37, pakai(mk(s(4, 1), 2), s(3, 3)), 12);
    cek(38, urut, 1020309);
    urut = 0;
    cek(39, pakai(mk(s(4, 1), 2), s(3, 3)) + s(1, 4), 13);
    cek(40, urut, 102030904);
    urut = 0;
    cek(41, pakai(mk(s(4, 1), 1), ubah()), 15);
    cek(42, urut, 10109);
    g = 5;

    urut = 0;
    tulis_arr(a, s(1, 1), s(2, 2));
    tulis_byte(10);
    cek(43, urut, 102);

    urut = 0;
    cek(44, baca_file(ts("no-such-file-alir", 1), a, s(2, 2)), 0 - 1);
    cek(45, urut, 102);

    urut = 0;
    out = teks_dari_arr(a, s(1, 1), s(2, 2));
    cetak_teks(out);
    bebas_teks(out);
    cek(46, urut, 102);

    urut = 0;
    tulis_arr(a, s(0, 1) + s(1, 2), s(1, 3));
    tulis_byte(10);
    cek(47, urut, 10203);

    bebas(p);
    bebas(q);
    daftar_bebas(d);
    daftar_bebas(e);
    kembali 0;
}
cek(0, utama(), 0);
cetak_teks("OK");
ALIR

expected=$'BC\nBC\nB\nOK'
failures=0
count=0

for compiler in alir-compiler stage0; do
    for mode in default fast; do
        if [ "$compiler" = stage0 ]; then
            if [ "$mode" = fast ]; then
                "$here/stage0" --fast "$src" "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            else
                "$here/stage0" "$src" "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            fi
        else
            if [ "$mode" = fast ]; then
                "$here/alir-compiler" --fast "$src" \
                    > "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            else
                "$here/alir-compiler" "$src" \
                    > "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            fi
        fi
        mode_ok=1
        for opt in -O0 -O1 -O2 -O3; do
            count=$((count + 1))
            bin="$tmp/eval.$compiler.$mode.$opt"
            if ! "$cc" -std=c11 "$opt" -Wall -Wextra -Werror \
                "$tmp/eval.$compiler.$mode.c" -o "$bin" \
                2>"$tmp/eval.$compiler.$mode.$opt.gcc"; then
                echo "FAIL eval-order/$compiler/$mode/$opt: gcc rejected output"
                cat "$tmp/eval.$compiler.$mode.$opt.gcc"
                failures=$((failures + 1))
                mode_ok=0
                continue
            fi
            set +e
            actual="$("$bin" 2>&1)"
            rc=$?
            set -e
            if [ "$rc" -ne 0 ] || [ "$actual" != "$expected" ]; then
                echo "FAIL eval-order/$compiler/$mode/$opt: rc=$rc got [$actual] want [$expected]"
                failures=$((failures + 1))
                mode_ok=0
            fi
        done
        if [ "$mode_ok" -eq 1 ]; then
            echo "PASS eval-order/$compiler/$mode (-O0..-O3)"
        fi
    done
done

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count eval-order runs failed"
    exit 1
fi
echo "all $count eval-order runs passed"
