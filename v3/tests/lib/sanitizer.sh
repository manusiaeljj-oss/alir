#!/usr/bin/env bash
# Deteksi kemampuan runtime sanitizer compiler C. Sourced oleh tes yang
# membutuhkan -fsanitize=...; jangan pernah menganggap tes sanitizer lulus
# diam-diam: bila runtime tidak ada, skrip pemanggil keluar 77 (skip) dan
# harness menghitungnya terpisah, atau gagal bila ALIR_REQUIRE_SANITIZERS=1.

san_probe() {
    local cc="$1"
    local flags="$2"
    printf 'int main(void){return 0;}\n' | \
        "$cc" -std=c11 -O2 -x c - $flags -o /dev/null >/dev/null 2>&1
}

san_require() {
    local cc="$1"
    local flags="$2"
    local label="${3:-sanitizer}"
    local err=""
    if san_probe "$cc" "$flags"; then
        return 0
    fi
    err="$(printf 'int main(void){return 0;}\n' | \
        "$cc" -std=c11 -O2 -x c - $flags -o /dev/null 2>&1)" || true
    err="${err%%$'\n'*}"
    [ -n "$err" ] || err="cc gagal menautkan program uji"
    if [ "${ALIR_REQUIRE_SANITIZERS:-0}" = "1" ]; then
        echo "FAIL: runtime sanitizer tidak tersedia ($label): $err" >&2
        return 1
    fi
    echo "SKIP (runtime sanitizer tidak tersedia: $err)"
    return 77
}

san_require_or_exit() {
    local rc=0
    san_require "$@" || rc=$?
    if [ "$rc" -ne 0 ]; then
        exit "$rc"
    fi
    return 0
}
