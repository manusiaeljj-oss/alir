#!/usr/bin/env bash
# Korpus masukan buruk statis: tidak boleh crash, dan keluaran tiap mode
# harus sesuai manifest cases.tsv. Dipakai harness (stage-1), sanitizer
# (stage-1 + kanonik), dan differential compiler.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
alir="${1:-$here/../../build/alir-v3}"
case "$alir" in
    /*) ;;
    *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;;
esac
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-robust.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT INT TERM

pass=0
fail=0
while IFS=$'\t' read -r file erc needle outfile extra; do
    case "$file" in ''|'#'*) continue ;; esac
    src="$here/$file"
    [ -f "$src" ] || { echo "robust FAIL: berkas hilang: $file" >&2; fail=$((fail + 1)); continue; }
    flagarr=()
    if [ -n "${extra:-}" ]; then
        read -r -a flagarr <<< "$extra"
        modes=(--run)
    else
        modes=(--run --emit-c --typecheck)
    fi
    for mode in "${modes[@]}"; do
        tag="${file}_${mode#--}_$((pass + fail))"
        set +e
        "$alir" ${flagarr[@]+"${flagarr[@]}"} "$mode" "$src" > "$tmp/$tag.out" 2> "$tmp/$tag.err"
        rc=$?
        set -e
        ok=1
        [ "$rc" -eq "$erc" ] || { echo "robust FAIL: $file $mode rc=$rc (harus $erc)" >&2; ok=0; }
        if grep -qE "AddressSanitizer|UndefinedBehaviorSanitizer|runtime error:|LeakSanitizer" "$tmp/$tag.err"; then
            echo "robust FAIL: $file $mode melaporkan sanitizer" >&2
            head -20 "$tmp/$tag.err" >&2
            ok=0
        fi
        if [ "$erc" -ne 0 ]; then
            [ "$needle" = "-" ] || grep -qF "$needle" "$tmp/$tag.err" || {
                echo "robust FAIL: $file $mode stderr tidak memuat '$needle'" >&2
                head -6 "$tmp/$tag.err" >&2
                ok=0
            }
            [ ! -s "$tmp/$tag.out" ] || { echo "robust FAIL: $file $mode menulis stdout saat galat" >&2; ok=0; }
        else
            [ ! -s "$tmp/$tag.err" ] || {
                echo "robust FAIL: $file $mode stderr harus kosong saat sukses" >&2
                head -6 "$tmp/$tag.err" >&2
                ok=0
            }
            if [ "$mode" = "--run" ]; then
                if [ "$outfile" != "-" ]; then
                    cmp -s "$here/$outfile" "$tmp/$tag.out" || {
                        echo "robust FAIL: $file --run stdout beda dari $outfile" >&2; ok=0
                    }
                fi
            elif [ "$mode" = "--emit-c" ]; then
                [ -s "$tmp/$tag.out" ] || { echo "robust FAIL: $file --emit-c stdout kosong" >&2; ok=0; }
            else
                [ ! -s "$tmp/$tag.out" ] || { echo "robust FAIL: $file --typecheck stdout harus kosong" >&2; ok=0; }
            fi
        fi
        if [ "$ok" -eq 1 ]; then pass=$((pass + 1)); else fail=$((fail + 1)); fi
    done
done < "$here/cases.tsv"
echo "robust: $pass lulus, $fail gagal"
[ "$fail" -eq 0 ]
