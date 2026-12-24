#!/usr/bin/env bash
# Tes pemasang skill desain-3d (HOME sementara; tidak menyentuh HOME asli).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
inst="$here/install.sh"
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
tmp="$(mktemp -d "$base/alir-skill.XXXXXX")"
trap 'chmod -R u+rwx "$tmp" 2>/dev/null || true; rm -rf "$tmp"' EXIT INT TERM
sh -n "$inst"
if command -v shellcheck >/dev/null 2>&1; then shellcheck "$inst"; fi
home="$tmp/home"; mkdir -p "$home/.claude"
fakebin="$tmp/bin"; mkdir -p "$fakebin"
printf '#!/bin/sh\nexit 0\n' > "$fakebin/opencode"; chmod +x "$fakebin/opencode"
proj="$tmp/proj"; mkdir -p "$proj"

# 1. deteksi opencode + claude (proyek default)
( cd "$proj" && HOME="$home" PATH="$fakebin:$PATH" "$inst" ) > "$tmp/o1"
for d in "$proj/.opencode/skills/desain-3d" "$proj/.claude/skills/desain-3d"; do
    [ -f "$d/SKILL.md" ] || { echo "skill install FAIL: SKILL.md hilang di $d" >&2; exit 1; }
    head -5 "$d/SKILL.md" | grep -q '^description: ' || { echo "skill install FAIL: description tidak ada" >&2; exit 1; }
    [ -f "$d/references/format-masukan.md" ] || { echo "skill install FAIL: references hilang" >&2; exit 1; }
    [ -f "$d/.alir-skill-desain-3d" ] || { echo "skill install FAIL: penanda hilang" >&2; exit 1; }
done

# 2. idempoten
before="$(find "$proj" -type f | sort | xargs cksum)"
( cd "$proj" && HOME="$home" PATH="$fakebin:$PATH" "$inst" ) > "$tmp/o2"
after="$(find "$proj" -type f | sort | xargs cksum)"
[ "$before" = "$after" ] || { echo "skill install FAIL: tidak idempoten" >&2; exit 1; }

# 3. --dry-run tidak menulis apa pun
proj2="$tmp/proj2"; mkdir -p "$proj2"
( cd "$proj2" && HOME="$home" PATH="$fakebin:$PATH" "$inst" --dry-run ) > "$tmp/o3"
[ -z "$(find "$proj2" -mindepth 1 -print -quit)" ] || { echo "skill install FAIL: dry-run menulis" >&2; exit 1; }

# 4. --agen membatasi target
proj3="$tmp/proj3"; mkdir -p "$proj3"
( cd "$proj3" && HOME="$home" PATH="$fakebin:$PATH" "$inst" --agen=opencode ) > "$tmp/o4"
[ -f "$proj3/.opencode/skills/desain-3d/SKILL.md" ] || { echo "skill install FAIL: opencode tidak terpasang" >&2; exit 1; }
[ ! -e "$proj3/.claude/skills/desain-3d" ] || { echo "skill install FAIL: claude ikut terpasang" >&2; exit 1; }

# 5. --hapus membersihkan
( cd "$proj" && HOME="$home" PATH="$fakebin:$PATH" "$inst" --hapus ) > "$tmp/o5"
[ ! -e "$proj/.opencode/skills/desain-3d" ] && [ ! -e "$proj/.claude/skills/desain-3d" ] || { echo "skill install FAIL: hapus tidak bersih" >&2; exit 1; }

# 6. --global memakai HOME sementara
( cd "$tmp" && HOME="$home" PATH="$fakebin:$PATH" "$inst" --global ) > "$tmp/o6"
[ -f "$home/.config/opencode/skills/desain-3d/SKILL.md" ] || { echo "skill install FAIL: global opencode" >&2; exit 1; }
[ -f "$home/.claude/skills/desain-3d/SKILL.md" ] || { echo "skill install FAIL: global claude" >&2; exit 1; }
( cd "$tmp" && HOME="$home" PATH="$fakebin:$PATH" "$inst" --global --hapus ) > "$tmp/o7"
[ ! -e "$home/.config/opencode/skills/desain-3d" ] && [ ! -e "$home/.claude/skills/desain-3d" ] || { echo "skill install FAIL: hapus global" >&2; exit 1; }

# 7. tidak menimpa direktori pengguna tanpa penanda
proj4="$tmp/proj4"; mkdir -p "$proj4/.claude/skills/desain-3d"
printf 'milik pengguna\n' > "$proj4/.claude/skills/desain-3d/user.txt"
set +e
( cd "$proj4" && HOME="$home" PATH="$fakebin:$PATH" "$inst" --agen=claude ) > "$tmp/o8" 2> "$tmp/e8"; rc=$?
set -e
[ "$rc" -ne 0 ] || { echo "skill install FAIL: menimpa direktori pengguna" >&2; exit 1; }
[ "$(cat "$proj4/.claude/skills/desain-3d/user.txt")" = "milik pengguna" ] || { echo "skill install FAIL: berkas pengguna berubah" >&2; exit 1; }

# 8. --agen=claude eksplisit tanpa deteksi
proj5="$tmp/proj5"; mkdir -p "$proj5"
( cd "$proj5" && HOME="$tmp/home2" PATH="/usr/bin:/bin" "$inst" --agen=claude ) > "$tmp/o9"
[ -f "$proj5/.claude/skills/desain-3d/SKILL.md" ] || { echo "skill install FAIL: agen eksplisit" >&2; exit 1; }
echo "skill install: proyek, global, dry-run, hapus, idempoten, konflik OK"
