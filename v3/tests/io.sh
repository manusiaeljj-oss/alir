#!/usr/bin/env bash
# Harness I/O v3.5: baca_stdin / tulis_file, interpreter vs C (val/slice/tabel).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
v3="$(cd "$here/.." && pwd)"
alir="${1:-$v3/build/alir-v3}"
case "$alir" in
    /*) ;;
    *) alir="$(cd "$(dirname "$alir")" && pwd)/$(basename "$alir")" ;;
esac
cc="${CC:-cc}"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-io.XXXXXX")"
trap 'chmod -R u+rwx "$tmp" 2>/dev/null || true; rm -rf "$tmp"' EXIT INT TERM
io="$here/io"

setup_dir() {
    local d="$1"
    mkdir -p "$d/adir" "$d/rodir"
    cp "$io/protect" "$d/protect"
    chmod 555 "$d/rodir"
}

run_prog() { # bin mode src indir out err workdir
    local bin="$1" mode="$2" src="$3" inp="$4" out="$5" err="$6" wd="$7" rc=0
    if [ "$mode" = "closed" ]; then
        (cd "$wd" && bash -c 'exec 0<&-; exec "$1" "$2"' _ "$bin" "$src" > "$out" 2> "$err") || rc=$?
    elif [ "$mode" = "pipe" ]; then
        (cd "$wd" && cat "$inp" | "$bin" "$src" > "$out" 2> "$err") || rc=$?
    else
        (cd "$wd" && "$bin" "$src" < "$inp" > "$out" 2> "$err") || rc=$?
    fi
    return "$rc"
}

check_files() { # tag di dc
    local tag="$1" di="$2" dc="$3" f li lc
    li="$(cd "$di" && find . -type f | sort)"
    lc="$(cd "$dc" && find . -type f | sort)"
    if [ "$li" != "$lc" ]; then
        echo "io FAIL $tag: daftar berkas berbeda" >&2
        diff -u <(printf '%s\n' "$li") <(printf '%s\n' "$lc") >&2 || true
        return 1
    fi
    while IFS= read -r f; do
        [ -n "$f" ] || continue
        f="${f#./}"
        if [ "$f" = "protect" ]; then
            cmp -s "$di/$f" "$io/protect" || { echo "io FAIL $tag: protect berubah" >&2; return 1; }
        elif [ -f "$io/$f.expected" ]; then
            cmp -s "$di/$f" "$io/$f.expected" || { echo "io FAIL $tag: isi $f salah" >&2; return 1; }
        else
            echo "io FAIL $tag: berkas tak terduga $f" >&2
            return 1
        fi
        cmp -s "$di/$f" "$dc/$f" || { echo "io FAIL $tag: byte $f beda interp vs C" >&2; return 1; }
    done <<< "$li"
    if [ -f "$io/$tag.outfiles" ]; then
        while IFS= read -r f; do
            [ -n "$f" ] || continue
            [ -f "$di/$f" ] || { echo "io FAIL $tag: keluaran $f tidak ada" >&2; return 1; }
            cmp -s "$di/$f" "$io/$f.expected" || { echo "io FAIL $tag: keluaran $f tidak cocok" >&2; return 1; }
        done < "$io/$tag.outfiles"
    fi
}

run_case() { # name flags...
    local name="$1"; shift
    local flags=("$@")
    local di="$tmp/$name.i" dc="$tmp/$name.c"
    local src="$io/$name.alir" exp="$io/$name.expected"
    local inp="$io/$name.in" mode="file" rc1=0 rc2=0
    [ -f "$inp" ] || inp="/dev/null"
    [ "$name" = "stdin_closed" ] && mode="closed"
    setup_dir "$di"; setup_dir "$dc"
    run_prog "$alir" "$mode" "$src" "$inp" "$di.out" "$di.err" "$di" || rc1=$?
    if ! "$alir" ${flags[@]+"${flags[@]}"} --emit-c "$src" > "$dc.c" 2> "$dc.ce"; then
        echo "io FAIL $name: emit-c gagal" >&2; head -8 "$dc.ce" >&2; return 1
    fi
    if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror "$dc.c" -o "$dc.bin" 2> "$dc.gcc"; then
        echo "io FAIL $name: C tidak dikompilasi" >&2; head -8 "$dc.gcc" >&2; return 1
    fi
    run_prog "$dc.bin" "$mode" "$src" "$inp" "$dc.out" "$dc.err" "$dc" || rc2=$?
    if [ "$rc1" != 0 ] || [ "$rc2" != 0 ]; then
        echo "io FAIL $name: rc interp=$rc1 C=$rc2" >&2
        cat "$di.err" "$dc.err" >&2 2>/dev/null || true
        return 1
    fi
    if [ -s "$di.err" ] || [ -s "$dc.err" ]; then
        echo "io FAIL $name: stderr tidak kosong" >&2
        cat "$di.err" "$dc.err" >&2
        return 1
    fi
    if [ "$name" = "stdin_closed" ]; then
        # fd 0 yang benar-benar tertutup -> -1 (EBADF); lingkungan yang
        # mengganti fd 0 dengan /dev/null (mis. Termux) -> 0. Keduanya sah,
        # yang penting interpreter dan C sama.
        if ! grep -Eq '^(-1|0)$' "$di.out" || ! cmp -s "$di.out" "$dc.out"; then
            echo "io FAIL $name: hasil fd0 tertutup tidak konsisten" >&2
            od -An -c "$di.out" "$dc.out" >&2
            return 1
        fi
    else
        cmp -s "$di.out" "$exp" || { echo "io FAIL $name: stdout interp beda" >&2; diff -u "$exp" "$di.out" | head -20 >&2 || true; return 1; }
        cmp -s "$dc.out" "$exp" || { echo "io FAIL $name: stdout C beda" >&2; diff -u "$exp" "$dc.out" | head -20 >&2 || true; return 1; }
    fi
    check_files "$name" "$di" "$dc" || return 1
}

# Default: seluruh kasus (val + slice); kasus writable dilewati hanya jika root.
for f in "$io"/*.alir; do
    name="$(basename "$f" .alir)"
    if [ "$name" = "file_unwritable" ] && [ "$(id -u)" -eq 0 ]; then
        continue
    fi
    run_case "$name" || exit 1
done

# Varian tabel (--no-unboxed) untuk array/slice int.
for name in file_write file_slice stdin_slice; do
    run_case "$name" --no-unboxed || exit 1
done

# Pipa vs berkas vs <&- untuk stdin_exact.
di="$tmp/pipe.i"; dc="$tmp/pipe.c"
setup_dir "$di"; setup_dir "$dc"
run_prog "$alir" pipe "$io/stdin_exact.alir" "$io/stdin_exact.in" "$di.out" "$di.err" "$di" || { echo "io FAIL pipe interp" >&2; exit 1; }
"$alir" --emit-c "$io/stdin_exact.alir" > "$dc.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$dc.c" -o "$dc.bin"
run_prog "$dc.bin" pipe "$io/stdin_exact.alir" "$io/stdin_exact.in" "$dc.out" "$dc.err" "$dc" || { echo "io FAIL pipe C" >&2; exit 1; }
cmp -s "$di.out" "$io/stdin_exact.expected" || { echo "io FAIL pipe output" >&2; exit 1; }
cmp -s "$dc.out" "$io/stdin_exact.expected" || { echo "io FAIL pipe C output" >&2; exit 1; }

echo "io: stdin/tulis_file, val/slice/tabel, pipe/berkas/<&- OK"
