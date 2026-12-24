#!/usr/bin/env bash
# Bandingkan hasil build+tes proyek dengan compiler baru vs compiler terkunci.
# Pemakaian: scripts/naik-versi-check.sh [--lama BIN] [--baru BIN] <proyek>
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/.." && pwd)"
wrapper="$repo/v3/alir"
lama="${ALIR_LAMA:-}"
baru="${ALIR_BARU:-}"
proj=""
usage() { echo "pemakaian: $0 [--lama compiler] [--baru compiler] <direktori-proyek>" >&2; }
while [ $# -gt 0 ]; do
    case "$1" in
        --lama) [ $# -ge 2 ] || { usage; exit 2; }; lama="$2"; shift 2 ;;
        --baru) [ $# -ge 2 ] || { usage; exit 2; }; baru="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        --) shift; break ;;
        -*) usage; exit 2 ;;
        *) proj="$1"; shift ;;
    esac
done
[ -n "$proj" ] && [ -d "$proj" ] || { usage; echo "naik-versi-check: proyek tidak ditemukan: $proj" >&2; exit 2; }
proj="$(cd "$proj" && pwd)"
[ -n "$lama" ] || { echo "naik-versi-check: compiler terkunci wajib (--lama atau ALIR_LAMA)" >&2; exit 2; }
[ -n "$baru" ] || baru="$repo/v3/build/alir-v3"
[ -x "$lama" ] || { echo "naik-versi-check: compiler lama tidak executable: $lama" >&2; exit 2; }
[ -x "$baru" ] || { echo "naik-versi-check: compiler baru tidak executable: $baru" >&2; exit 2; }
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-naik.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM

run_one() { # tag compiler
    local tag="$1" bin="$2" d="$tmp/$1" rc=0 brc=0 trc=0 p
    mkdir -p "$d"
    set +e
    ALIR_BIN="$bin" "$wrapper" build "$proj" > "$d/build.out" 2> "$d/build.err"; brc=$?
    printf '%s\n' "$brc" > "$d/build.rc"
    if [ "$brc" -eq 0 ]; then
        p="$(tail -n 1 "$d/build.out")"
        if [ -x "$p" ]; then
            "$p" < /dev/null > "$d/run.out" 2> "$d/run.err"; rc=$?
        else
            rc=127
        fi
    else
        rc=125
    fi
    printf '%s\n' "$rc" > "$d/run.rc"
    if [ -f "$proj/alir.toml" ] || [ -d "$proj/tests" ] || [ -f "$proj/run.sh" ] || [ -f "$proj/tests/run.sh" ]; then
        set +e
        ALIR_BIN="$bin" "$wrapper" test "$proj" > "$d/test.out" 2> "$d/test.err"; trc=$?
        set -e
    fi
    printf '%s\n' "$trc" > "$d/test.rc"
    # buang binary/berkas build agar tidak mempengaruhi perbandingan
    rm -rf "$proj/build"
}

run_one baru "$baru"
run_one lama "$lama"
bad=0
for f in build.out build.err build.rc run.out run.err run.rc test.out test.err test.rc; do
    if ! cmp -s "$tmp/baru/$f" "$tmp/lama/$f"; then
        echo "naik-versi-check: beda: $f" >&2
        diff -u "$tmp/lama/$f" "$tmp/baru/$f" | head -30 >&2 || true
        bad=1
    fi
done
if [ "$bad" -ne 0 ]; then
    echo "naik-versi-check: GAGAL (keluaran compiler baru berbeda dari terkunci)" >&2
    exit 1
fi
echo "naik-versi-check: OK (baru == lama)"
