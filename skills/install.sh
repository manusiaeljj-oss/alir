#!/bin/sh
# Pemasang skill desain-3d untuk opencode / Claude Code (ADR 0014/v3.6).
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
src="$here/desain-3d"
name="desain-3d"
mode="proyek"
do_hapus=0
dry=0
agen="semua"
agen_set=0
projdir="."

usage() {
    cat >&2 <<'EOF'
pemakaian: skills/install.sh [--proyek DIR] [--global] [--dry-run] [--hapus]
                             [--agen=opencode|claude|semua]
  --proyek DIR  pasang ke .opencode/skills dan/atau .claude/skills di DIR
                 (default: direktori kerja saat ini)
  --global      pasang ke ~/.config/opencode/skills dan ~/.claude/skills
  --dry-run     tampilkan rencana tanpa menulis apa pun
  --hapus       hapus pemasangan skill (hanya direktori bertanda)
  --agen=...    pilih agen (default: semua yang terdeteksi)
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --proyek)
            mode="proyek"
            if [ $# -ge 2 ] && [ "${2#-}" = "$2" ]; then projdir="$2"; shift 2; else shift; fi
            ;;
        --proyek=*)
            mode="proyek"; projdir="${1#--proyek=}"; shift
            ;;
        --global) mode="global"; shift ;;
        --dry-run) dry=1; shift ;;
        --hapus) do_hapus=1; shift ;;
        --agen=*)
            agen="${1#--agen=}"; agen_set=1; shift
            ;;
        --agen)
            [ $# -ge 2 ] || { usage; exit 2; }
            agen="$2"; agen_set=1; shift 2
            ;;
        -h|--help) usage; exit 0 ;;
        *) usage; echo "install: opsi tidak dikenal: $1" >&2; exit 2 ;;
    esac
done
case "$agen" in
    semua|opencode|claude) ;;
    *) echo "install: agen tidak dikenal: $agen" >&2; exit 2 ;;
esac
[ -d "$src" ] || { echo "install: sumber skill tidak ditemukan: $src" >&2; exit 2; }

detect_opencode() { command -v opencode >/dev/null 2>&1; }
detect_claude() { [ -d "${HOME:-}/.claude" ]; }

sel_opencode=0
sel_claude=0
if [ "$agen_set" -eq 1 ]; then
    case "$agen" in
        opencode) sel_opencode=1 ;;
        claude) sel_claude=1 ;;
        semua) sel_opencode=1; sel_claude=1 ;;
    esac
else
    if detect_opencode; then sel_opencode=1; fi
    if detect_claude; then sel_claude=1; fi
    if [ "$sel_opencode" -eq 0 ] && [ "$sel_claude" -eq 0 ]; then
        echo "install: tidak ada agen terdeteksi (opencode/Claude Code); tidak ada yang dipasang" >&2
        exit 0
    fi
fi

if [ "$mode" = "global" ]; then
    base_open="${HOME:-}/.config/opencode/skills"
    base_claude="${HOME:-}/.claude/skills"
else
    projdir_abs=$(CDPATH='' cd -- "$projdir" 2>/dev/null && pwd) || { echo "install: direktori proyek tidak ada: $projdir" >&2; exit 2; }
    base_open="$projdir_abs/.opencode/skills"
    base_claude="$projdir_abs/.claude/skills"
fi
targets=""
[ "$sel_opencode" -eq 1 ] && targets="$targets $base_open/$name"
[ "$sel_claude" -eq 1 ] && targets="$targets $base_claude/$name"

same_contents() {
    d="$1"
    [ -f "$d/SKILL.md" ] || return 1
    cmp -s "$src/SKILL.md" "$d/SKILL.md" || return 1
    [ -d "$d/references" ] || return 1
    for f in "$src"/references/*; do
        b=$(basename "$f")
        [ -f "$d/references/$b" ] || return 1
        cmp -s "$f" "$d/references/$b" || return 1
    done
    return 0
}

for t in $targets; do
    if [ "$do_hapus" -eq 1 ]; then
        if [ ! -e "$t" ]; then
            echo "install: belum terpasang: $t"
            continue
        fi
        if [ ! -f "$t/.alir-skill-desain-3d" ]; then
            echo "install: menolak menghapus direktori tanpa penanda skill: $t" >&2
            exit 1
        fi
        if [ "$dry" -eq 1 ]; then
            echo "dry-run: hapus $t"
        else
            rm -rf "$t"
            echo "install: dihapus $t"
        fi
        continue
    fi
    if [ -e "$t" ]; then
        if [ -f "$t/.alir-skill-desain-3d" ]; then
            if same_contents "$t"; then
                echo "install: sudah terpasang (identik): $t"
                continue
            fi
            if [ "$dry" -eq 1 ]; then echo "dry-run: perbarui $t"; continue; fi
            rm -rf "$t"
        else
            if [ -n "$(ls -A "$t" 2>/dev/null || true)" ]; then
                echo "install: menolak menimpa direktori pengguna tanpa penanda skill: $t" >&2
                exit 1
            fi
            if [ "$dry" -eq 1 ]; then echo "dry-run: pasang ke $t"; continue; fi
            rmdir "$t"
        fi
    fi
    if [ "$dry" -eq 1 ]; then
        echo "dry-run: pasang ke $t"
        continue
    fi
    mkdir -p "$t/references"
    cp "$src/SKILL.md" "$t/SKILL.md"
    cp "$src"/references/* "$t/references/"
    printf 'desain-3d v3.7.1\n' > "$t/.alir-skill-desain-3d"
    echo "install: terpasang di $t"
done
