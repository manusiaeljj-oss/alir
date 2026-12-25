#!/usr/bin/env bash
# Gerbang rilis mekanis Alir. Pemakaian: scripts/release-gate.sh <versi>
# Skrip TIDAK membuat tag; ia hanya mencetak "SIAP TAG" atau alasan penolakan.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/.." && pwd)"
version="${1:-}"
if [ -z "$version" ]; then
    echo "pemakaian: $0 <versi> (mis. 3.7.1)" >&2
    exit 2
fi
cd "$repo"

reasons=()
tolak() { reasons+=("$*"); }

# (a) working tree bersih dan HEAD == origin/main.
if [ -n "$(git status --porcelain)" ]; then
    tolak "working tree tidak bersih (git status --porcelain tidak kosong)"
fi
if ! git fetch --quiet origin main 2>/dev/null; then
    tolak "tidak dapat git fetch origin main"
fi
head_sha="$(git rev-parse HEAD 2>/dev/null || true)"
origin_sha="$(git rev-parse origin/main 2>/dev/null || true)"
if [ -z "$head_sha" ] || [ "$head_sha" != "$origin_sha" ]; then
    tolak "HEAD ($head_sha) != origin/main ($origin_sha)"
fi

# (b) VERSION, CHANGELOG.md, README konsisten dengan <versi>.
if [ ! -s VERSION ]; then
    tolak "VERSION hilang/kosong"
else
    cur="$(tr -d '[:space:]' < VERSION)"
    [ "$cur" = "$version" ] || tolak "VERSION=$cur != $version"
fi
if ! grep -q "^## v${version} " CHANGELOG.md 2>/dev/null; then
    tolak "CHANGELOG.md tidak memuat entri '## v${version} '"
fi
if ! grep -q "v${version}" README.md 2>/dev/null; then
    tolak "README.md tidak menyebut v${version}"
fi
if ! python3 v3/tests/version-check.py >/dev/null 2>&1; then
    tolak "v3/tests/version-check.py gagal"
fi

# (c) semua job wajib pada commit HEAD success (daftar dari .github/required-jobs.txt).
required=()
optional=()
if [ ! -f .github/required-jobs.txt ]; then
    tolak ".github/required-jobs.txt hilang"
else
    while IFS= read -r line || [ -n "$line" ]; do
        line="${line%%#*}"
        line="$(printf '%s' "$line" | sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//')"
        [ -n "$line" ] || continue
        if [[ "$line" == opsional:* ]]; then
            name="${line#opsional:}"
            name="$(printf '%s' "$name" | sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//')"
            [ -n "$name" ] && optional+=("$name")
        else
            required+=("$line")
        fi
    done < .github/required-jobs.txt
fi
if [ "${#required[@]}" -eq 0 ]; then
    tolak "daftar job wajib kosong"
fi

if ! command -v gh >/dev/null 2>&1; then
    tolak "gh tidak tersedia untuk memeriksa CI"
elif ! gh auth status >/dev/null 2>&1; then
    tolak "gh belum login (gh auth status gagal)"
else
    slug="$(gh repo view --json nameWithOwner --jq .nameWithOwner 2>/dev/null || true)"
    if [ -z "$slug" ]; then
        tolak "tidak dapat menentukan repositori GitHub"
    else
        runs="$(gh api "repos/$slug/actions/runs?head_sha=$head_sha&per_page=30" \
            --jq '[.workflow_runs[] | select(.name=="CI")] | sort_by(.created_at) | reverse | .[] | [.id,.status,.conclusion] | @tsv' 2>/dev/null || true)"
        if [ -z "$runs" ]; then
            tolak "tidak ada run CI untuk commit $head_sha"
        else
            IFS=$'\t' read -r run_id run_status run_concl <<< "$(printf '%s\n' "$runs" | head -n1)"
            if [ "$run_status" != "completed" ]; then
                tolak "run CI $run_id untuk $head_sha belum selesai ($run_status)"
            elif [ "$run_concl" != "success" ]; then
                tolak "run CI $run_id untuk $head_sha berkesimpulan $run_concl"
            fi
            jobs_tsv="$(gh api --paginate "repos/$slug/actions/runs/$run_id/jobs" \
                --jq '.jobs[] | [.name,.status,.conclusion] | @tsv' 2>/dev/null || true)"
            find_job() {
                printf '%s\n' "$jobs_tsv" | awk -F '\t' -v n="$1" '$1==n {print $2 "\t" $3; f=1; exit} END {if (!f) exit 1}'
            }
            for job in "${required[@]}"; do
                if ! res="$(find_job "$job")"; then
                    tolak "job wajib CI tidak ditemukan: $job"
                    continue
                fi
                IFS=$'\t' read -r jstatus jconcl <<< "$res"
                if [ "$jstatus" != "completed" ] || [ "$jconcl" != "success" ]; then
                    tolak "job wajib CI $job: status=$jstatus conclusion=$jconcl"
                fi
            done
            for job in "${optional[@]}"; do
                if res="$(find_job "$job")"; then
                    IFS=$'\t' read -r jstatus jconcl <<< "$res"
                    if [ "$jstatus" != "completed" ] || [ "$jconcl" != "success" ]; then
                        echo "release-gate: PERINGATAN job opsional $job: status=$jstatus conclusion=$jconcl" >&2
                    fi
                else
                    echo "release-gate: PERINGATAN job opsional $job tidak ditemukan" >&2
                fi
            done
        fi
    fi
fi

# Bila pemeriksaan awal gagal, jangan buang waktu build.
if [ "${#reasons[@]}" -ne 0 ]; then
    echo "release-gate: DITOLAK untuk v$version" >&2
    for r in "${reasons[@]}"; do echo "  - $r" >&2; done
    exit 1
fi

# (d) gate penuh pada build bersih.
base="${TMPDIR:-}"
if [ -z "$base" ] || [ ! -d "$base" ]; then
    if [ -n "${PREFIX:-}" ] && [ -d "$PREFIX/tmp" ]; then base="$PREFIX/tmp"; else base="/tmp"; fi
fi
log="$(mktemp "$base/alir-gate.XXXXXX")"
trap 'rm -f "$log"' EXIT
export ALIR_REQUIRE_SANITIZERS="${ALIR_REQUIRE_SANITIZERS:-1}"
rm -rf "$repo/v3/build"
if ! make -C "$repo/v3" all check docs-check release-check > "$log" 2>&1; then
    echo "release-gate: gate build/test gagal; tail log:" >&2
    tail -60 "$log" >&2
    exit 1
fi
if [ -n "$(git status --porcelain)" ]; then
    echo "release-gate: build/test mencemari working tree" >&2
    git status --porcelain >&2
    exit 1
fi
tarball="$repo/dist/alir-$version.tar.gz"
if [ -s "$tarball" ]; then
    echo "release-gate: tarball $tarball"
    echo "release-gate: sha256 $(sha256sum "$tarball" | awk '{print $1}')"
else
    echo "release-gate: PERINGATAN tarball $tarball tidak ditemukan setelah release-check" >&2
fi
echo "SIAP TAG"
