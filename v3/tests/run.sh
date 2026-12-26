#!/usr/bin/env bash
# Harness uji Alir v3 — dokumen, regresi seed v0.2, frontend, interpreter
# referensi vs backend C11, optimizer/--explain-checks, batas resource,
# impor, kompatibilitas daftar_int, dan fixpoint self-host.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
root="$(cd "$v3/.." && pwd)"
cc="${CC:-gcc}"
tmp="$(mktemp -d)"
tmp="$(cd "$tmp" && pwd)"
trap 'rm -rf "$tmp"' EXIT

fail=0
pass=0
skip=0
ok()   { pass=$((pass + 1)); }
bad()  { echo "FAIL: $*" >&2; fail=$((fail + 1)); }

diff_ri=0

# Jalankan program dengan interpreter referensi dan biner hasil --emit-c,
# lalu bandingkan stdout, stderr, dan kode keluar. Argumen sebelum '--'
# adalah flag compiler; sesudah '--' adalah argumen program.
run_diff() {
    local src="$1"; shift
    local flags=() pargs=() saw=0 a
    for a in "$@"; do
        if [ "$a" = "--" ] && [ "$saw" -eq 0 ]; then
            saw=1
            continue
        fi
        if [ "$saw" -eq 0 ]; then flags+=("$a"); else pargs+=("$a"); fi
    done

    set +e
    "$alir" ${flags[@]+"${flags[@]}"} "$src" -- ${pargs[@]+"${pargs[@]}"} \
        > "$tmp/di.out" 2> "$tmp/di.err"
    diff_ri=$?
    set -e

    if ! "$alir" ${flags[@]+"${flags[@]}"} --emit-c "$src" \
        > "$tmp/di.c" 2> "$tmp/di.ce"; then
        bad "differential $src: --emit-c gagal"
        head -8 "$tmp/di.ce" >&2
        return 1
    fi
    if ! "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/di.c" -o "$tmp/di.bin" 2> "$tmp/di.gcc"; then
        bad "differential $src: C hasil tidak dikompilasi"
        head -8 "$tmp/di.gcc" >&2
        return 1
    fi

    set +e
    bash -c 'exec -a "$1" "$2" "${@:3}"' _ "$src" "$tmp/di.bin" \
        ${pargs[@]+"${pargs[@]}"} > "$tmp/di.cout" 2> "$tmp/di.cerr"
    local rc=$?
    set -e

    if [ "$diff_ri" -ne "$rc" ]; then
        bad "differential $src: kode keluar interp=$diff_ri C=$rc"
        return 1
    fi
    if ! cmp -s "$tmp/di.out" "$tmp/di.cout"; then
        bad "differential $src: stdout berbeda"
        diff -u "$tmp/di.out" "$tmp/di.cout" | head -20 >&2 || true
        return 1
    fi
    if ! cmp -s "$tmp/di.err" "$tmp/di.cerr"; then
        bad "differential $src: stderr berbeda"
        diff -u "$tmp/di.err" "$tmp/di.cerr" | head -20 >&2 || true
        return 1
    fi
    return 0
}

check_valid() {
    local src="$1"; shift
    local exp="${src%.alir}.expected"
    if run_diff "$src" "$@"; then
        if cmp -s "$exp" "$tmp/di.out"; then
            ok
        else
            bad "output $src tidak cocok dengan $(basename "$exp")"
            diff -u "$exp" "$tmp/di.out" | head -20 >&2 || true
        fi
    fi
}

# Program besar hanya lewat backend C; interpreter referensi sengaja tidak
# diubah (lihat catatan v3.0.1), jadi differential penuh tidak dijalankan.
# Differential tiga arah v3.3: interpreter, C tanpa rewind, C rewind+poison.
check_frame3() {
    local src="$1"
    local exp="${src%.alir}.expected"
    local ri rce rno rpo rcc
    set +e
    "$alir" "$src" > "$tmp/f3.io" 2> "$tmp/f3.ie"
    ri=$?
    "$alir" --no-frame-rewind --emit-c "$src" > "$tmp/f3.no.c" 2> "$tmp/f3.no.ce"
    rce=$?
    set -e
    if [ "$rce" -ne 0 ]; then
        bad "frame3 $src: --no-frame-rewind --emit-c gagal"
        head -6 "$tmp/f3.no.ce" >&2
        return 1
    fi
    if ! "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/f3.no.c" -o "$tmp/f3.no.bin" 2> "$tmp/f3.no.gcc"; then
        bad "frame3 $src: C tanpa rewind tidak dikompilasi"
        head -6 "$tmp/f3.no.gcc" >&2
        return 1
    fi
    set +e
    "$tmp/f3.no.bin" > "$tmp/f3.no.out" 2> "$tmp/f3.no.err"
    rno=$?
    set -e
    if ! "$alir" --poison-rewind --emit-c "$src" > "$tmp/f3.po.c" 2> "$tmp/f3.po.ce"; then
        bad "frame3 $src: --poison-rewind --emit-c gagal"
        head -6 "$tmp/f3.po.ce" >&2
        return 1
    fi
    if ! "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/f3.po.c" -o "$tmp/f3.po.bin" 2> "$tmp/f3.po.gcc"; then
        bad "frame3 $src: C poison tidak dikompilasi"
        head -6 "$tmp/f3.po.gcc" >&2
        return 1
    fi
    set +e
    ALIR_POISON_REWIND=1 "$tmp/f3.po.bin" > "$tmp/f3.po.out" 2> "$tmp/f3.po.err"
    rpo=$?
    set -e
    rcc=0
    if [ "$ri" -ne "$rno" ] || [ "$ri" -ne "$rpo" ]; then rcc=1; fi
    if ! cmp -s "$tmp/f3.io" "$tmp/f3.no.out" || ! cmp -s "$tmp/f3.io" "$tmp/f3.po.out"; then rcc=1; fi
    if ! cmp -s "$tmp/f3.ie" "$tmp/f3.no.err" || ! cmp -s "$tmp/f3.ie" "$tmp/f3.po.err"; then rcc=1; fi
    if [ "$rcc" -ne 0 ]; then
        bad "frame3 $src: keluaran tiga arah berbeda (interp=$ri no=$rno poison=$rpo)"
        diff -u "$tmp/f3.io" "$tmp/f3.po.out" | head -20 >&2 || true
        diff -u "$tmp/f3.ie" "$tmp/f3.po.err" | head -20 >&2 || true
        return 1
    fi
    if [ -f "$exp" ]; then
        if ! cmp -s "$exp" "$tmp/f3.io"; then
            bad "frame3 $src: output tidak cocok dengan $(basename "$exp")"
            diff -u "$exp" "$tmp/f3.io" | head -20 >&2 || true
            return 1
        fi
    fi
    ok
    return 0
}

check_c_only() {
    local src="$1"
    local exp="${src%.alir}.expected"
    if ! "$alir" --emit-c "$src" > "$tmp/co.c" 2> "$tmp/co.ce"; then
        bad "C-only $src: --emit-c gagal"
        head -8 "$tmp/co.ce" >&2
        return 1
    fi
    if ! "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/co.c" -o "$tmp/co.bin" 2> "$tmp/co.gcc"; then
        bad "C-only $src: C hasil tidak dikompilasi"
        head -8 "$tmp/co.gcc" >&2
        return 1
    fi
    if ! "$tmp/co.bin" > "$tmp/co.out" 2> "$tmp/co.err"; then
        bad "C-only $src: program gagal"
        head -8 "$tmp/co.err" >&2
        return 1
    fi
    if cmp -s "$exp" "$tmp/co.out"; then
        ok
    else
        bad "C-only $src: output tidak cocok dengan $(basename "$exp")"
        diff -u "$exp" "$tmp/co.out" | head -20 >&2 || true
    fi
}

check_panic() {
    local src="$1" code="$2"
    if run_diff "$src"; then
        if [ "$diff_ri" -eq 70 ] && grep -qF "alir panic [$code]" "$tmp/di.err"; then
            ok
        else
            bad "panic $src: kode keluar $diff_ri atau kode panic '$code' tidak cocok"
            head -4 "$tmp/di.err" >&2
        fi
    fi
}

check_limit() {
    local lim="$1" src="$2" pat="$3"; shift 3
    set +e
    "$alir" --limit "$lim" "$@" "$src" > "$tmp/lim.out" 2> "$tmp/lim.err"
    local rc=$?
    set -e
    if [ "$rc" -eq 1 ] && grep -qF "$pat" "$tmp/lim.err"; then
        ok
    else
        bad "limit $lim: kode keluar $rc atau pola '$pat' tidak ditemukan"
        head -4 "$tmp/lim.err" >&2
    fi
}

cli_rc2() {
    local desc="$1"; shift
    set +e
    "$alir" "$@" > "$tmp/cli.out" 2> "$tmp/cli.err"
    local rc=$?
    set -e
    if [ "$rc" -eq 2 ]; then
        ok
    else
        bad "$desc: kode keluar $rc (harus 2)"
    fi
}

# --- Fase 0: kelengkapan dokumen ------------------------------------------
for f in docs/spec.md \
         docs/adr/0001-model-memori-dan-error.md \
         docs/adr/0002-bahasa-implementasi-dan-bootstrap.md \
         docs/adr/0003-ir-verifier-optimizer.md \
         docs/adr/0004-budget-dan-batas-resource.md; do
    if [ -s "$v3/$f" ]; then ok; else bad "dokumen hilang/kosong: $f"; fi
done

# --- Seed v0.2 (dibekukan) ------------------------------------------------
seed="$tmp/seed"
if "$cc" -std=c11 -O2 -Wall -Wextra -Wno-unused-function \
    "$root/selfhost/compiler.c" -o "$seed" 2>"$tmp/seed.err"; then
    ok
else
    bad "seed v0.2 gagal dibangun"
    cat "$tmp/seed.err" >&2
fi

if [ -x "$seed" ]; then
    # Fixpoint seed v0.2: compiler.c == v0.2(compiler.alir)
    if "$seed" "$root/selfhost/compiler.alir" > "$tmp/compiler.c" 2>"$tmp/fp.err"; then
        if cmp -s "$root/selfhost/compiler.c" "$tmp/compiler.c"; then
            ok
        else
            bad "fixpoint seed v0.2 tidak byte-identik"
        fi
    else
        bad "seed gagal mengompilasi compiler.alir"
        cat "$tmp/fp.err" >&2
    fi

    # Korpus regresi v0.2 (oracle: *.expected)
    for src in "$root"/selfhost/examples/v02/*.flow; do
        name="$(basename "$src" .flow)"
        expected="$root/selfhost/examples/v02/$name.expected"
        cout="$tmp/$name.c"
        if ! "$seed" "$src" > "$cout" 2>"$tmp/$name.cerr"; then
            bad "v0.2 $name: seed menolak"
            cat "$tmp/$name.cerr" >&2
            continue
        fi
        if ! "$cc" -std=c11 -O0 -Wall -Wextra -Werror -Wno-unused-function "$cout" -o "$tmp/$name.bin" 2>"$tmp/$name.gcc"; then
            bad "v0.2 $name: C hasil tidak dikompilasi"
            cat "$tmp/$name.gcc" >&2
            continue
        fi
        "$tmp/$name.bin" > "$tmp/$name.out" 2>"$tmp/$name.rerr" || true
        if cmp -s "$expected" "$tmp/$name.out"; then
            ok
        else
            bad "v0.2 $name: stdout berbeda dari $name.expected"
        fi
    done
fi

# --- Fase 1: bangun compiler v3 dari seed lalu uji frontend -----------------
alir="$tmp/alir-v3"
if [ -x "$seed" ]; then
    if (cd "$v3" && "$seed" --fast compiler.alir > "$tmp/alir-v3.c" 2>"$tmp/alir-v3.cerr") &&
       "$cc" -std=c11 -O2 -I"$v3" -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-parentheses-equality "$tmp/alir-v3.c" -o "$alir" 2>"$tmp/alir-v3.ccerr"; then
        ok
    else
        bad "compiler v3 gagal dibangun dari seed"
        cat "$tmp/alir-v3.cerr" "$tmp/alir-v3.ccerr" >&2 2>/dev/null || true
    fi
fi

if [ -x "$alir" ]; then
    arith="$v3/tests/programs/arith.alir"
    opt_branch="$v3/tests/programs/opt_branch.alir"
    loop_checks="$v3/tests/programs/loop_checks.alir"

    # Korpus v0.2: interpreter referensi + backend C harus cocok dengan
    # oracle *.expected pada mode kompatibilitas.
    for src in "$root"/selfhost/examples/v02/*.flow; do
        name="$(basename "$src" .flow)"
        exp="$root/selfhost/examples/v02/$name.expected"
        if run_diff "$src" --kompat-v02; then
            if cmp -s "$exp" "$tmp/di.out"; then
                ok
            else
                bad "korpus v02 $name: stdout tidak cocok expected"
                diff -u "$exp" "$tmp/di.out" | head -10 >&2 || true
            fi
        fi
    done

    # Program v3 positif (termasuk slice param, unchecked beralasan, teks ==).
    if "$alir" "$v3/tests/frontend/ok_v3.alir" > /dev/null 2>"$tmp/ok_v3.err"; then
        ok
    else
        bad "v3 frontend menolak tests/frontend/ok_v3.alir"
        cat "$tmp/ok_v3.err" >&2
    fi

    # Diagnostik negatif: kode keluar 1, lokasi berkas:baris:kolom, snippet,
    # dan saran harus tercetak.
    for src in "$v3"/tests/frontend/neg/*.alir; do
        name="$(basename "$src")"
        expect="$(cat "${src%.alir}.expect")"
        set +e
        "$alir" "$src" > "$tmp/$name.out" 2> "$tmp/$name.err"
        rc=$?
        set -e
        if [ "$rc" -ne 1 ]; then
            bad "negatif $name: kode keluar $rc (harus 1)"
        elif ! grep -qF "$expect" "$tmp/$name.err"; then
            bad "negatif $name: tidak memuat '$expect'"
            head -6 "$tmp/$name.err" >&2
        elif ! grep -q "= saran:" "$tmp/$name.err" || ! grep -q "|" "$tmp/$name.err"; then
            bad "negatif $name: snippet/saran tidak lengkap"
        else
            ok
        fi
    done

    # Mode frontend/IR.
    for mode in --tokens --parse --typecheck --dump-ir; do
        if "$alir" "$mode" "$arith" > /dev/null 2>"$tmp/mode.err"; then
            ok
        else
            bad "mode $mode gagal pada arith.alir"
            head -6 "$tmp/mode.err" >&2
        fi
    done

    # Program v3: output expected + differential interpreter vs C.
    for name in arith arith_literals struct_values opt_branch loop_checks \
                unchecked_checks builtins shortcircuit zero_values strings \
                stdlib_teks stdlib_json nul_stderr byte_roundtrip \
                gabung_alias gabung_nul gabung_kosong nilai_array nilai_struct nilai_bersarang nilai_lintas_ambang bitops float_core float_math unused_global; do
        check_valid "$v3/tests/programs/$name.alir"
    done
    check_c_only "$v3/tests/programs/gabung_loop.alir"
    # Differential representasi: seluruh program aktif harus sama dengan
    # --no-unboxed (backend tabel lama di mode native).
    for name in arith arith_literals struct_values opt_branch loop_checks \
                unchecked_checks builtins shortcircuit zero_values strings \
                stdlib_teks stdlib_json nul_stderr byte_roundtrip \
                gabung_alias gabung_nul gabung_kosong nilai_array nilai_struct nilai_bersarang nilai_lintas_ambang bitops float_core float_math; do
        check_valid "$v3/tests/programs/$name.alir" --no-unboxed
    done
    check_valid "$v3/tests/programs/argv.alir" -- satu dua
    check_valid "$v3/tests/programs/daftar.alir" --kompat-v02
    check_valid "$v3/tests/imports/main.alir"
    check_valid "$v3/tests/imports/komentar/main.alir"
    check_valid "$v3/tests/imports/modul/main.alir"
    check_valid "$v3/tests/imports/transitif/main.alir"

    # Fase 4 v3.2: sistem modul native (namespace, publik, alias, source map).
    mkdir -p "$tmp/mod"
    printf 'publik fungsi helper() -> int { kembali 1; }\n' > "$tmp/mod/a.alir"
    printf 'fungsi rahasia() -> int { kembali 2; }\n' > "$tmp/mod/b.alir"
    printf 'impor "a.alir" sebagai A;\nimpor "b.alir" sebagai B;\ncetak(B.rahasia());\n' > "$tmp/mod/priv.alir"
    set +e
    "$alir" "$tmp/mod/priv.alir" > /dev/null 2> "$tmp/mod/priv.err"
    rc=$?
    set -e
    if [ "$rc" -eq 1 ] && grep -qF "error[E4001]" "$tmp/mod/priv.err" &&
       grep -qF "tambahkan publik di $tmp/mod/b.alir:1" "$tmp/mod/priv.err"; then
        ok
    else
        bad "modul: akses non-publik tidak error/saran dengan benar"
        head -6 "$tmp/mod/priv.err" >&2
    fi
    printf 'publik fungsi helper() -> int { kembali 2; }\n' > "$tmp/mod/b.alir"
    printf 'impor "a.alir";\nimpor "b.alir";\ncetak(helper());\n' > "$tmp/mod/coll.alir"
    set +e
    "$alir" "$tmp/mod/coll.alir" > /dev/null 2> "$tmp/mod/coll.err"
    rc=$?
    set -e
    if [ "$rc" -eq 1 ] && grep -qF "error[E4002]" "$tmp/mod/coll.err" &&
       grep -qF "$tmp/mod/a.alir:1" "$tmp/mod/coll.err"; then
        ok
    else
        bad "modul: tabrakan impor tanpa alias tidak dilaporkan di titik impor"
        head -6 "$tmp/mod/coll.err" >&2
    fi
    printf 'publik fungsi salah() -> int {\n  kembali "x";\n}\n' > "$tmp/mod/b.alir"
    printf 'impor "b.alir" sebagai B;\ncetak(B.salah());\n' > "$tmp/mod/salah.alir"
    set +e
    "$alir" "$tmp/mod/salah.alir" > /dev/null 2> "$tmp/mod/salah.err"
    rc=$?
    set -e
    if [ "$rc" -eq 1 ] && grep -qF "$tmp/mod/b.alir:2:3: error[E3015]" "$tmp/mod/salah.err"; then
        ok
    else
        bad "modul: diagnostik di modul impor tidak menunjuk berkas/baris asli"
        head -6 "$tmp/mod/salah.err" >&2
    fi
    printf 'publik fungsi gagal() -> int {\n  state a: int[2] = {1, 2};\n  state x: int = 3;\n  kembali a[x];\n}\n' > "$tmp/mod/b.alir"
    printf 'impor "b.alir" sebagai B;\ncetak(B.gagal());\n' > "$tmp/mod/panik.alir"
    set +e
    "$alir" "$tmp/mod/panik.alir" > /dev/null 2> "$tmp/mod/panik.err"
    rc=$?
    set -e
    if [ "$rc" -eq 70 ] && grep -qF "berkas $tmp/mod/b.alir, baris 4" "$tmp/mod/panik.err"; then
        ok
    else
        bad "modul: panic runtime tidak menunjuk baris asli modul"
        cat "$tmp/mod/panik.err" >&2
    fi
    printf 'publik fungsi cek(n: int) -> int {\n  state a: int[4];\n  a[n] = 1;\n  kembali a[n];\n}\n' > "$tmp/mod/b.alir"
    printf 'impor "b.alir" sebagai B;\ncetak(B.cek(1));\n' > "$tmp/mod/cek.alir"
    if "$alir" --explain-checks "$tmp/mod/cek.alir" > "$tmp/mod/cek.out" 2> "$tmp/mod/cek.err" &&
       grep -qF "$tmp/mod/b.alir:3:" "$tmp/mod/cek.out"; then
        ok
    else
        bad "modul: --explain-checks tidak menunjuk berkas/baris modul"
        head -5 "$tmp/mod/cek.out" >&2
    fi
    printf 'fungsi helper() -> int { kembali 1; }\n' > "$tmp/mod/a.alir"
    printf 'fungsi helper() -> int { kembali 2; }\n' > "$tmp/mod/b.alir"
    printf 'impor "a.alir" sebagai A;\nimpor "b.alir" sebagai B;\ncetak(A.helper() + B.helper());\n' > "$tmp/mod/old.alir"
    # v3.3: --kompat-modul dihapus; opsi usang harus ditolak dengan jelas.
    set +e
    "$alir" --kompat-modul "$tmp/mod/old.alir" > /dev/null 2> "$tmp/mod/old.err"
    rc=$?
    set -e
    if [ "$rc" -eq 2 ] && grep -qF "opsi tidak dikenal: --kompat-modul" "$tmp/mod/old.err"; then
        ok
    else
        bad "modul: --kompat-modul harus ditolak dengan pesan opsi tidak dikenal (rc=$rc)"
        head -6 "$tmp/mod/old.err" >&2
    fi

    # Fase 5 v3.4: port native galat (tanpa FFI write), byte NUL dipertahankan.
    printf 'impor "%s/native/galat.alir" sebagai G;\nG.galat_byte(65);\nG.galat_byte(0);\nG.galat_byte(66);\n' "$v3" > "$tmp/galat_drv.alir"
    if "$alir" --emit-c "$tmp/galat_drv.alir" > "$tmp/galat_drv.c" 2> "$tmp/galat_drv.ce" &&
       "$cc" -std=c11 -O0 -Wall -Wextra -Werror "$tmp/galat_drv.c" -o "$tmp/galat_drv.bin" 2> "$tmp/galat_drv.gcc" &&
       "$tmp/galat_drv.bin" > /dev/null 2> "$tmp/galat_drv.err" &&
       [ "$(od -An -t u1 "$tmp/galat_drv.err" | tr -d ' \n')" = "65066" ]; then
        ok
    else
        bad "native/galat.alir tidak menulis byte 65,0,66 ke stderr"
        head -6 "$tmp/galat_drv.ce" "$tmp/galat_drv.gcc" "$tmp/galat_drv.err" >&2 2>/dev/null || true
    fi

    # Fase 2 v3.3: korpus escape/frame-aman, differential tiga arah dengan
    # poison rewind (interpreter == C tanpa rewind == C rewind+poison).
    for src in "$v3"/tests/frame/*.alir; do
        check_frame3 "$src"
    done
    if "$alir" --explain-memory "$v3/tests/frame/escape_global.alir" > "$tmp/fw1.out" 2>"$tmp/fw1.err" &&
       grep -qF "frame watermark: dimatikan: menulis teks ke global \`log\`" "$tmp/fw1.out" &&
       "$alir" --explain-memory "$v3/tests/frame/rekursi.alir" > "$tmp/fw2.out" 2>"$tmp/fw2.err" &&
       grep -qF "frame watermark: aktif [hitung]" "$tmp/fw2.out" &&
       "$alir" --no-frame-rewind --explain-memory "$v3/tests/frame/rekursi.alir" > "$tmp/fw3.out" 2>"$tmp/fw3.err" &&
       grep -qF "dinonaktifkan oleh --no-frame-rewind" "$tmp/fw3.out"; then
        ok
    else
        bad "--explain-memory tidak melaporkan status frame watermark"
        head -10 "$tmp/fw1.out" "$tmp/fw2.out" "$tmp/fw3.out" >&2 2>/dev/null || true
    fi

    # Regresi memori v3.0.1: 20.000 gabung di loop harus linear. Sebelum
    # patch, maxrss ~194 MiB pada perangkat referensi; ambang 40 MiB.
    cat > "$tmp/gabung_mem.alir" <<'EOF'
state s: teks = "";
state i: int = 0;
selama (i < 20000) {
    s = teks_gabung(s, "x");
    i = i + 1;
}
cetak(panjang(s));
EOF
    if "$alir" --emit-c "$tmp/gabung_mem.alir" > "$tmp/gabung_mem.c" 2> "$tmp/gabung_mem.ce" &&
       "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/gabung_mem.c" -o "$tmp/gabung_mem.bin" 2> "$tmp/gabung_mem.gcc" &&
       [ "$("$tmp/gabung_mem.bin")" = "20000" ]; then
        mem_rss="$(python3 - "$tmp/gabung_mem.bin" <<'PY'
import resource
import subprocess
import sys
subprocess.run([sys.argv[1]], check=True, stdout=subprocess.DEVNULL)
print(resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss)
PY
)"
        if [ -n "$mem_rss" ] && [ "$mem_rss" -lt 40960 ]; then
            ok
        else
            bad "maxrss gabung 20000 = ${mem_rss:-?} KiB (harus < 40960)"
        fi
    else
        bad "regresi memori gabung 20000 gagal dibangun/dijalankan"
        head -8 "$tmp/gabung_mem.ce" "$tmp/gabung_mem.gcc" >&2 2>/dev/null || true
    fi

    # Fase 0 v3.1: --mem-stats deterministik dan batas memori runtime (env).
    if "$alir" --mem-stats --emit-c "$arith" > "$tmp/stats.c" 2> "$tmp/stats.ce" &&
       "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/stats.c" -o "$tmp/stats.bin" 2> "$tmp/stats.gcc" &&
       "$tmp/stats.bin" > "$tmp/stats.out" 2> "$tmp/stats.err" &&
       grep -qE '^alir-stats: obj=[0-9]+ cell=[0-9]+ sbyte=[0-9]+ sinfo=[0-9]+ rewind=[0-9]+ reclaimed_bytes=[0-9]+ daftar=[0-9]+ daftar_bytes=[0-9]+$' "$tmp/stats.err"; then
        ok
    else
        bad "--mem-stats tidak mencetak angka deterministik"
        head -8 "$tmp/stats.ce" "$tmp/stats.gcc" "$tmp/stats.err" >&2 2>/dev/null || true
    fi
    set +e
    ALIR_MEM_LIMIT_BYTES=16 "$tmp/stats.bin" > /dev/null 2> "$tmp/memlim.err"
    rc=$?
    set -e
    if [ "$rc" -eq 70 ] && grep -qF "alir panic [alokasi]" "$tmp/memlim.err"; then
        ok
    else
        bad "batas memori runtime env tidak panic alokasi (rc=$rc)"
        head -4 "$tmp/memlim.err" >&2
    fi

    # Reklamasi nyata: fungsi frame-aman yang mengalokasikan teks lokal harus
    # melaporkan rewind/reclaimed > 0 dan tetap datar pada dua ukuran N.
    cat > "$tmp/frame_stats.alir" <<'EOF'
fungsi kerja(i: int) -> int {
    state t: teks = teks_gabung("abc", "def");
    kembali panjang(t) + i;
}
state i: int = 0;
state acc: int = 0;
selama (i < 1000) {
    acc = acc + kerja(i);
    i = i + 1;
}
cetak(acc);
EOF
    if "$alir" --mem-stats --emit-c "$tmp/frame_stats.alir" > "$tmp/frame_stats.c" 2>"$tmp/frame_stats.ce" &&
       "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$tmp/frame_stats.c" -o "$tmp/frame_stats.bin" 2>"$tmp/frame_stats.gcc" &&
       "$tmp/frame_stats.bin" > "$tmp/frame_stats.out" 2>"$tmp/frame_stats.err" &&
       grep -qE 'rewind=[1-9][0-9]* reclaimed_bytes=[1-9][0-9]*' "$tmp/frame_stats.err"; then
        ok
    else
        bad "--mem-stats tidak melaporkan rewind/reclaimed untuk fungsi frame-aman"
        head -8 "$tmp/frame_stats.ce" "$tmp/frame_stats.gcc" "$tmp/frame_stats.err" >&2 2>/dev/null || true
    fi

    # tulis_galat harus menulis byte NUL apa adanya (bukan berhenti di NUL).
    set +e
    "$alir" "$v3/tests/programs/nul_stderr.alir" > "$tmp/nul.out" 2> "$tmp/nul.err"
    rc=$?
    set -e
    if [ "$rc" -eq 0 ] && [ "$(od -An -t u1 "$tmp/nul.err" | tr -d ' \n')" = "65066" ]; then
        ok
    else
        bad "tulis_galat memotong byte NUL (rc=$rc)"
        od -An -t u1 "$tmp/nul.err" >&2
    fi

    # --no-opt tetap semantik sama dan mempertahankan semua cek.
    for name in arith opt_branch loop_checks shortcircuit strings; do
        check_valid "$v3/tests/programs/$name.alir" --no-opt
    done

    # Subperintah `run` setara mode default (termasuk argumen setelah --).
    if "$alir" run "$arith" > "$tmp/run.out" 2>"$tmp/run.err" &&
       cmp -s "$v3/tests/programs/arith.expected" "$tmp/run.out"; then
        ok
    else
        bad "subperintah run gagal pada arith.alir"
        cat "$tmp/run.err" >&2
    fi
    if "$alir" run "$v3/tests/programs/argv.alir" -- satu dua > "$tmp/run2.out" 2>"$tmp/run2.err" &&
       cmp -s "$v3/tests/programs/argv.expected" "$tmp/run2.out"; then
        ok
    else
        bad "subperintah run -- argumen gagal pada argv.alir"
        cat "$tmp/run2.err" >&2
    fi

    # Fase 2 v3.2: trap pembersihan temp saat SIGINT.
    if python3 "$v3/tests/trap_check.py" "$v3/alir" "$alir" > "$tmp/trap.out" 2> "$tmp/trap.err"; then
        ok
    else
        bad "trap pembersihan temp v3/alir gagal"
        cat "$tmp/trap.err" >&2
    fi

    # Fase 1 v3.1: `alir run` lewat C, --interp memaksa interpreter, dan
    # fallback interpreter bila cc tidak tersedia. Output/kode keluar sama.
    if ALIR_BIN="$alir" "$v3/alir" run "$arith" > "$tmp/rc.out" 2> "$tmp/rc.err" &&
       ALIR_BIN="$alir" "$v3/alir" run --interp "$arith" > "$tmp/ri.out" 2> "$tmp/ri.err" &&
       cmp -s "$tmp/rc.out" "$tmp/ri.out" && cmp -s "$tmp/rc.err" "$tmp/ri.err"; then
        ok
    else
        bad "alir run lewat C berbeda dari --interp pada arith.alir"
    fi
    set +e
    ALIR_BIN="$alir" "$v3/alir" run "$v3/tests/programs/panic_div.alir" > /dev/null 2> "$tmp/rp1.err"
    rp1=$?
    ALIR_BIN="$alir" "$v3/alir" run --interp "$v3/tests/programs/panic_div.alir" > /dev/null 2> "$tmp/rp2.err"
    rp2=$?
    set -e
    if [ "$rp1" -eq 70 ] && [ "$rp2" -eq 70 ] && cmp -s "$tmp/rp1.err" "$tmp/rp2.err"; then
        ok
    else
        bad "alir run/--interp panic tidak identik (rc=$rp1/$rp2)"
    fi
    if CC=tidak-ada-cc ALIR_BIN="$alir" "$v3/alir" run "$arith" > "$tmp/rf.out" 2> "$tmp/rf.err" &&
       cmp -s "$v3/tests/programs/arith.expected" "$tmp/rf.out"; then
        ok
    else
        bad "fallback interpreter alir run gagal saat cc tidak ada"
    fi

    # Panic runtime: kode keluar 70 dan format pesan sama di kedua backend.
    check_panic "$v3/tests/programs/panic_overflow.alir" overflow
    check_panic "$v3/tests/programs/panic_div.alir" bagi-nol
    check_panic "$v3/tests/programs/panic_mod.alir" modulo-nol
    check_panic "$v3/tests/programs/panic_min_div.alir" overflow
    check_panic "$v3/tests/programs/panic_index.alir" indeks
    check_panic "$v3/tests/programs/panic_range.alir" rentang
    check_panic "$v3/tests/programs/panic_arg.alir" argumen
    check_panic "$v3/tests/programs/panic_alloc.alir" alokasi
    check_panic "$v3/tests/programs/panic_exit.alir" rentang
    check_panic "$v3/tests/programs/panic_tulisarr.alir" indeks
    check_panic "$v3/tests/programs/panic_byteseks.alir" indeks

    # --explain-checks: keputusan, bukti, dan daftar unchecked.
    if "$alir" --explain-checks "$opt_branch" > "$tmp/branch.explain" 2>"$tmp/br.err" &&
       grep -qF "chk_div dieliminasi bukti=[100,100] pk=6" "$tmp/branch.explain" &&
       grep -qF "chk_mul dieliminasi bukti=[0,100] pk=5" "$tmp/branch.explain" &&
       grep -qF "chk_add dieliminasi bukti=[0,1000] pk=3" "$tmp/branch.explain" &&
       grep -qF "chk_div dipertahankan" "$tmp/branch.explain"; then
        ok
    else
        bad "--explain-checks opt_branch tidak memuat keputusan/bukti yang diharapkan"
        head -10 "$tmp/branch.explain" >&2
    fi

    if "$alir" --explain-checks "$loop_checks" > "$tmp/loop.explain" 2>"$tmp/lp.err" &&
       grep -qF "chk_bounds dieliminasi bukti=[0,4] pk=1" "$tmp/loop.explain" &&
       grep -qF "chk_sub dieliminasi bukti=[0,4] pk=4" "$tmp/loop.explain"; then
        ok
    else
        bad "--explain-checks loop_checks tidak membuktikan bounds/sub loop"
        head -20 "$tmp/loop.explain" >&2
    fi

    if "$alir" --explain-checks "$v3/tests/programs/unchecked_checks.alir" \
           > "$tmp/uc.explain" 2>"$tmp/uc.err" &&
       grep -qF 'unchecked "akses terjamin oleh pemanggil"' "$tmp/uc.explain" &&
       grep -qF "cek-dilepas=1" "$tmp/uc.explain"; then
        ok
    else
        bad "--explain-checks tidak mencatat blok unchecked + jumlah cek"
        cat "$tmp/uc.explain" >&2
    fi

    # && / || dalam kondisi: fakta cabang membuktikan bounds di jalur benar
    # untuk kedua operator.
    if "$alir" --explain-checks "$v3/tests/programs/shortcircuit.alir" \
           > "$tmp/sc.explain" 2>"$tmp/sc.err" &&
       grep -qF "chk_bounds dieliminasi bukti=[0,4] pk=1" "$tmp/sc.explain"; then
        # baris 44 (akses via ||) dan baris 50 (akses via &&)
        if grep -qE 'shortcircuit\.alir:44:[0-9]+ chk_bounds dieliminasi bukti=\[0,4\] pk=1' "$tmp/sc.explain" &&
           grep -qE 'shortcircuit\.alir:50:[0-9]+ chk_bounds dieliminasi bukti=\[0,4\] pk=1' "$tmp/sc.explain"; then
            ok
        else
            bad "--explain-checks shortcircuit tidak membuktikan bounds pada && dan ||"
            grep 'shortcircuit' "$tmp/sc.explain" | tail -8 >&2
        fi
    else
        bad "--explain-checks shortcircuit gagal"
        cat "$tmp/sc.err" >&2
    fi

    if "$alir" --opt-stats --emit-c "$opt_branch" > /dev/null 2> "$tmp/optstats.err" &&
       grep -qE '^opt-stats: fn=0 name=div_pos blocks=[0-9]+ passes=[0-9]+ iter=[0-9]+ merge_changed=[0-9]+ merge_same=[0-9]+$' "$tmp/optstats.err" &&
       grep -q 'merge_changed=' "$tmp/optstats.err" && grep -q 'merge_same=' "$tmp/optstats.err"; then
        ok
    else
        bad "--opt-stats tidak mencetak statistik per fungsi"
        head -8 "$tmp/optstats.err" >&2
    fi

    if "$alir" --no-opt --explain-checks "$opt_branch" > "$tmp/noopt.explain" 2>"$tmp/no.err" &&
       grep -qF "chk_div dipertahankan" "$tmp/noopt.explain" &&
       ! grep -q "dieliminasi" "$tmp/noopt.explain"; then
        ok
    else
        bad "--no-opt --explain-checks masih mengeliminasi cek"
        cat "$tmp/noopt.explain" >&2
    fi

    if "$alir" --no-opt --explain-checks "$v3/tests/programs/unchecked_checks.alir" \
           > "$tmp/ucno.explain" 2>"$tmp/ucno.err" &&
       grep -qF "chk_bounds dipertahankan" "$tmp/ucno.explain" &&
       grep -qF "cek-dilepas=1" "$tmp/ucno.explain"; then
        ok
    else
        bad "--no-opt --explain-checks unchecked tidak sesuai"
        cat "$tmp/ucno.explain" >&2
    fi

    # Fase 6: --explain-memory melaporkan nilai C vs tabel beserta alasan.
    if "$alir" --explain-memory "$v3/tests/programs/nilai_array.alir" \
           > "$tmp/mem1.out" 2> "$tmp/mem1.err" &&
       grep -qF "nilai C (statis)" "$tmp/mem1.out" &&
       grep -qF "nilai C (stack)" "$tmp/mem1.out"; then
        ok
    else
        bad "--explain-memory tidak melaporkan nilai C stack/statis"
        head -10 "$tmp/mem1.out" >&2
    fi
    if "$alir" --no-unboxed --explain-memory "$v3/tests/programs/nilai_array.alir" \
           > "$tmp/mem2.out" 2> "$tmp/mem2.err" &&
       grep -qF "mode --no-unboxed" "$tmp/mem2.out"; then
        ok
    else
        bad "--explain-memory --no-unboxed tidak melaporkan alasan mode"
        head -10 "$tmp/mem2.out" >&2
    fi
    if "$alir" --explain-memory "$v3/tests/programs/nilai_lintas_ambang.alir" \
           > "$tmp/mem3.out" 2> "$tmp/mem3.err" &&
       grep -qF "melewati ambang" "$tmp/mem3.out"; then
        ok
    else
        bad "--explain-memory tidak melaporkan agregat melewati ambang"
        head -10 "$tmp/mem3.out" >&2
    fi

    # Impor: siklus ditolak.
    set +e
    "$alir" "$v3/tests/imports/cycle.alir" >/dev/null 2>"$tmp/cyc.err"
    rc=$?
    set -e
    if [ "$rc" -eq 1 ] && grep -qF "siklus impor" "$tmp/cyc.err"; then
        ok
    else
        bad "impor siklus: kode keluar $rc atau pesan tidak ditemukan"
        head -4 "$tmp/cyc.err" >&2
    fi

    # Batas resource (CLI --limit) harus diagnostik jelas, keluar 1.
    check_limit "token=5" "$arith" "batas token"
    check_limit "input-bytes=8" "$v3/tests/imports/main.alir" "input-bytes"
    check_limit "total-sumber-bytes=50" "$v3/tests/imports/main.alir" "total-sumber-bytes"
    check_limit "kedalaman-ast=2" "$v3/tests/programs/deep_expr.alir" "kedalaman AST"
    check_limit "jumlah-fungsi=1" "$v3/tests/frontend/ok_v3.alir" "jumlah fungsi"
    check_limit "jumlah-global=1" "$arith" "jumlah variabel global"
    check_limit "jumlah-simbol-scope=1" "$v3/tests/frontend/ok_v3.alir" "satu scope"
    check_limit "instruksi-ir=2" "$arith" "instruksi IR"
    check_limit "output-bytes=100" "$arith" "output-bytes" --emit-c
    check_limit "modul=2" "$v3/tests/imports/main.alir" "batas modul"
    check_limit "arena-bytes=100" "$arith" "batas arena terlampaui"

    # Batas dari lingkungan dan prioritas --limit (CLI menimpa env).
    set +e
    ALIR_LIMIT_TOKEN=5 "$alir" "$arith" >/dev/null 2>"$tmp/env.err"
    rc=$?
    set -e
    if [ "$rc" -eq 1 ] && grep -qF "batas token" "$tmp/env.err"; then
        ok
    else
        bad "ALIR_LIMIT_TOKEN tidak diterapkan (rc=$rc)"
        head -4 "$tmp/env.err" >&2
    fi
    if ALIR_LIMIT_TOKEN=5 "$alir" --limit token=1000 "$arith" >/dev/null 2>"$tmp/env2.err"; then
        ok
    else
        bad "--limit tidak menimpa ALIR_LIMIT_TOKEN"
        head -4 "$tmp/env2.err" >&2
    fi

    # Backend C harus bersih pada -Wall -Wextra -Werror.
    if "$alir" --emit-c "$arith" > "$tmp/wall.c" 2>"$tmp/wall.e" &&
       "$cc" -std=c11 -O2 -Wall -Wextra -Wno-unused-function -Werror \
           "$tmp/wall.c" -o "$tmp/wall.bin" 2>"$tmp/wall.gcc"; then
        ok
    else
        bad "C hasil generate tidak bersih pada -Wall -Wextra -Werror"
        head -8 "$tmp/wall.gcc" >&2
    fi

    # Tooling inti: manifest alir.toml, build, test, fmt.
    mkdir -p "$tmp/proj/src" "$tmp/proj/tests"
    printf 'nama = "uji_app"\nutama = "src/main.alir"\nuji = "tests"\n' > "$tmp/proj/alir.toml"
    printf 'cetak(20 + 22);\n' > "$tmp/proj/src/main.alir"
    printf 'cetak(1 + 2);\n' > "$tmp/proj/tests/satu.alir"
    printf '3\n' > "$tmp/proj/tests/satu.expected"
    set +e
    ALIR_BIN="$alir" "$v3/alir" build "$tmp/proj" > "$tmp/build.out" 2>"$tmp/build.err"
    rc=$?
    set -e
    if [ "$rc" -eq 0 ] && [ -x "$tmp/proj/build/uji_app" ] &&
       "$tmp/proj/build/uji_app" > "$tmp/proj.run" 2>/dev/null &&
       [ "$(cat "$tmp/proj.run")" = "42" ]; then
        ok
    else
        bad "alir build gagal (rc=$rc)"
        cat "$tmp/build.err" >&2
    fi
    if ALIR_BIN="$alir" "$v3/alir" run "$tmp/proj/src/main.alir" \
           > "$tmp/proj.run2" 2>"$tmp/proj.run2err" &&
       [ "$(cat "$tmp/proj.run2")" = "42" ]; then
        ok
    else
        bad "alir run gagal"
        cat "$tmp/proj.run2err" >&2
    fi
    if ALIR_BIN="$alir" "$v3/alir" test "$tmp/proj" > "$tmp/proj.test" 2>"$tmp/proj.testerr" &&
       grep -qF "1 lulus, 0 gagal" "$tmp/proj.test"; then
        ok
    else
        bad "alir test gagal"
        cat "$tmp/proj.testerr" >&2
    fi
    printf 'fungsi f() -> int {\n kembali 1;\n}\ncetak(f());\n' > "$tmp/proj/fmt.alir"
    if ALIR_BIN="$alir" "$v3/alir" fmt "$tmp/proj/fmt.alir" &&
       "$alir" "$tmp/proj/fmt.alir" > "$tmp/proj.fmtout" 2>"$tmp/proj.fmterr" &&
       [ "$(cat "$tmp/proj.fmtout")" = "1" ]; then
        ok
    else
        bad "alir fmt merusak program"
        cat "$tmp/proj.fmterr" >&2
    fi

    # Fuzzing deterministik: differential interpreter vs C dan mutasi compiler.
    if TMPDIR="$tmp" python3 "$v3/tests/fuzz_diff.py" "$alir" 4 1 > "$tmp/fuzzdiff.out" 2>"$tmp/fuzzdiff.err" &&
       grep -qF "0 gagal" "$tmp/fuzzdiff.out"; then
        ok
    else
        bad "fuzz differential gagal"
        cat "$tmp/fuzzdiff.out" "$tmp/fuzzdiff.err" >&2
    fi
    if TMPDIR="$tmp" python3 "$v3/tests/fuzz_compiler.py" "$alir" 15 1 > "$tmp/fuzzmut.out" 2>"$tmp/fuzzmut.err" &&
       grep -qF "0 gagal" "$tmp/fuzzmut.out"; then
        ok
    else
        bad "fuzz mutasi compiler gagal"
        cat "$tmp/fuzzmut.out" "$tmp/fuzzmut.err" >&2
    fi

    # Kesalahan pemakaian CLI harus keluar 2.
    cli_rc2 "tanpa argumen"
    cli_rc2 "opsi tak dikenal" --opsi-aneh "$arith"
    cli_rc2 "limit tanpa nilai" --limit token "$arith"
    cli_rc2 "limit nilai bukan angka" --limit token=abc "$arith"
    cli_rc2 "argumen posisional berlebih" "$arith" ekstra
    if "$alir" --help >/dev/null 2>"$tmp/help.err"; then ok; else bad "--help gagal"; fi

    # Helper sanitizer + tes sadar lingkungan (skip dihitung terpisah).
    if "$here/lib/test-sanitizer.sh" > "$tmp/santest.out" 2> "$tmp/santest.err"; then
        ok
    else
        bad "lib/test-sanitizer.sh gagal"
        cat "$tmp/santest.out" "$tmp/santest.err" >&2
    fi

    # Fase 1 v3.5: grid operator bit, panic, UBSan, presedensi, optimizer.
    set +e
    "$here/bitops.sh" "$alir" > "$tmp/bitops.out" 2>"$tmp/bitops.err"
    rc=$?
    set -e
    if [ "$rc" -eq 0 ]; then
        ok
    elif [ "$rc" -eq 77 ]; then
        skip=$((skip + 1))
        cat "$tmp/bitops.out"
    else
        bad "bitops.sh gagal"
        cat "$tmp/bitops.out" "$tmp/bitops.err" >&2
    fi

    # Fase 2 v3.5: baca_stdin / tulis_file (val, slice, tabel, gagal, fd0).
    if "$here/io.sh" "$alir" > "$tmp/io.out" 2>"$tmp/io.err"; then
        ok
    else
        bad "io.sh gagal"
        cat "$tmp/io.out" "$tmp/io.err" >&2
    fi

    # Fase 1 v3.6: tipe float inti (grid bit, panic, literal, unchecked, storage).
    set +e
    "$here/float_core.sh" "$alir" > "$tmp/flt.out" 2>"$tmp/flt.err"
    rc=$?
    set -e
    if [ "$rc" -eq 0 ]; then
        ok
    elif [ "$rc" -eq 77 ]; then
        skip=$((skip + 1))
        cat "$tmp/flt.out"
    else
        bad "float_core.sh gagal"
        cat "$tmp/flt.out" "$tmp/flt.err" >&2
    fi

    # Fase 2 v3.6: matematika, cetak/parse, konversi bit f32.
    set +e
    "$here/float_math.sh" "$alir" > "$tmp/fm.out" 2>"$tmp/fm.err"
    rc=$?
    set -e
    if [ "$rc" -eq 0 ]; then
        ok
    elif [ "$rc" -eq 77 ]; then
        skip=$((skip + 1))
        cat "$tmp/fm.out"
    else
        bad "float_math.sh gagal"
        cat "$tmp/fm.out" "$tmp/fm.err" >&2
    fi

    # Fase 3 v3.6: kompatibilitas, penguncian versi, korpus emas.
    if "$here/compat/run.sh" "$alir" > "$tmp/compat.out" 2>"$tmp/compat.err"; then
        ok
    else
        bad "compat/run.sh gagal"
        cat "$tmp/compat.out" "$tmp/compat.err" >&2
    fi
    if "$here/version.sh" "$alir" > "$tmp/ver.out" 2>"$tmp/ver.err"; then
        ok
    else
        bad "version.sh gagal"
        cat "$tmp/ver.out" "$tmp/ver.err" >&2
    fi

    # Fase 4 v3.6: contoh penerimaan alir-desain (ukur) dan skill/pemasang.
    if "$root/examples/alir-desain/test.sh" "$alir" > "$tmp/desain.out" 2>"$tmp/desain.err"; then
        ok
    else
        bad "alir-desain test.sh gagal"
        cat "$tmp/desain.out" "$tmp/desain.err" >&2
    fi
    # Fase 3 v3.7.1: teks runtime tertanam sinkron dengan header/wrapper.
    if python3 "$here/rt-sync.py" > "$tmp/rtsync.out" 2>"$tmp/rtsync.err"; then
        ok
    else
        bad "rt-sync.py gagal"
        cat "$tmp/rtsync.out" "$tmp/rtsync.err" >&2
    fi
    # Stage-1 GCC/Clang -O2: helper static ber-label asm tidak boleh dibuang.
    if "$here/toolchain-symbols.sh" > "$tmp/toolsym.out" 2>"$tmp/toolsym.err"; then
        ok
    else
        bad "toolchain-symbols.sh gagal"
        cat "$tmp/toolsym.out" "$tmp/toolsym.err" >&2
    fi

    # Fase 2 v3.7.1: korpus masukan buruk statis (mode --run/--emit-c/--typecheck).
    if "$here/robust/run.sh" "$alir" > "$tmp/robust.out" 2>"$tmp/robust.err"; then
        ok
    else
        bad "robust/run.sh gagal"
        cat "$tmp/robust.out" "$tmp/robust.err" >&2
    fi
    # Fase 1/2 v3.7: daftar native dan perakit.
    if "$here/collections.sh" "$alir" > "$tmp/coll.out" 2>"$tmp/coll.err"; then
        ok
    else
        bad "collections.sh gagal"
        cat "$tmp/coll.out" "$tmp/coll.err" >&2
    fi
    # Fase 3 v3.7: ambil_env/ada_file.
    if "$here/env_io.sh" "$alir" > "$tmp/env.out" 2>"$tmp/env.err"; then
        ok
    else
        bad "env_io.sh gagal"
        cat "$tmp/env.out" "$tmp/env.err" >&2
    fi
    # Fase 4 v3.7: pustaka JSON baru di lib/json.
    if "$root/lib/json/test.sh" "$alir" > "$tmp/json.out" 2>"$tmp/json.err"; then
        ok
    else
        bad "lib/json/test.sh gagal"
        cat "$tmp/json.out" "$tmp/json.err" >&2
    fi
    if "$root/skills/test-install.sh" > "$tmp/skill.out" 2>"$tmp/skill.err"; then
        ok
    else
        bad "skills/test-install.sh gagal"
        cat "$tmp/skill.out" "$tmp/skill.err" >&2
    fi

    # Fase 3 v3.5: alir-token (BPE byte-level) vs fixture minbpe, interp vs C.
    if "$root/examples/alir-token/test.sh" "$alir" > "$tmp/tok.out" 2>"$tmp/tok.err"; then
        ok
    else
        bad "alir-token test.sh gagal"
        cat "$tmp/tok.out" "$tmp/tok.err" >&2
    fi

    # Definisi seed v3: compiler.c kanonik = hasil v3 compile compiler.alir.
    # CI membangun stage-1 dari seed v0.2, membandingkan keluarannya dengan
    # v3/compiler.c, lalu membuktikan fixpoint dari compiler.c tersebut.
    if (cd "$v3" && "$alir" --kompat-v02 --emit-c compiler.alir > "$tmp/stage2.c" 2>"$tmp/st2.err"); then
        ok
        if cmp -s "$v3/compiler.c" "$tmp/stage2.c"; then
            ok
        else
            bad "v3/compiler.c kanonik tidak sama dengan hasil v3 compile compiler.alir"
        fi
        if "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$v3/compiler.c" -o "$tmp/alir-stage2" 2>"$tmp/st2.gcc"; then
            ok
            if (cd "$v3" && "$tmp/alir-stage2" --kompat-v02 --typecheck compiler.alir >/dev/null 2>"$tmp/st2tc.err"); then
                ok
            else
                bad "stage2 menolak typecheck compiler.alir"
                head -8 "$tmp/st2tc.err" >&2
            fi
            if (cd "$v3" && "$tmp/alir-stage2" --kompat-v02 --emit-c compiler.alir > "$tmp/stage3.c" 2>"$tmp/st3.err") &&
               cmp -s "$v3/compiler.c" "$tmp/stage3.c"; then
                ok
            else
                bad "fixpoint v3 compiler.c != stage3.c"
                head -8 "$tmp/st3.err" >&2
            fi
            if (cd "$v3" && "$tmp/alir-stage2" tests/programs/arith.alir > "$tmp/st2out" 2>"$tmp/st2run.err") &&
               cmp -s "$v3/tests/programs/arith.expected" "$tmp/st2out"; then
                ok
            else
                bad "stage2 gagal menjalankan arith.alir dengan output benar"
                head -8 "$tmp/st2run.err" >&2
            fi
        else
            bad "C kanonik v3/compiler.c gagal dikompilasi"
            head -8 "$tmp/st2.gcc" >&2
        fi
    else
        bad "stage1 gagal emit-c compiler.alir"
        head -8 "$tmp/st2.err" >&2
    fi
fi

echo "v3 harness: $pass lulus, $skip dilewati, $fail gagal"
if [ "${ALIR_REQUIRE_SANITIZERS:-0}" = "1" ] && [ "$skip" -ne 0 ]; then
    echo "FAIL: ALIR_REQUIRE_SANITIZERS=1 tetapi $skip cek dilewati" >&2
    fail=$((fail + 1))
fi
if [ -f "$here/expected-count" ]; then
    exp="$(tr -d '[:space:]' < "$here/expected-count")"
    total=$((pass + skip))
    if [ "$total" -ne "$exp" ]; then
        echo "FAIL: jumlah cek harness $total ($pass lulus + $skip dilewati) != expected-count $exp" >&2
        fail=$((fail + 1))
    fi
fi
[ "$fail" -eq 0 ]
