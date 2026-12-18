#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/.." && pwd)"
cc="${CC:-gcc}"
compiler="$root/selfhost/build/alir-standalone"

if [ ! -x "$compiler" ]; then
    "$root/selfhost/standalone.sh" >/dev/null
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

cat > "$tmp/test_stdlib.alir" <<ALIR
impor "$here/teks.alir";

state s0: teks = int_ke_teks(0);
state s1: teks = int_ke_teks(123456);
state s2: teks = int_ke_teks(-42);
state s3: teks = int_ke_teks(-9223372036854775807 - 1);
cetak_teks(s0);
cetak_teks(s1);
cetak_teks(s2);
cetak_teks(s3);
bebas_teks(s0);
bebas_teks(s1);
bebas_teks(s2);
bebas_teks(s3);

jika (teks_valid_int("42") && teks_valid_int("-9223372036854775808") && teks_valid_int("9223372036854775808") == salah && teks_valid_int("12a") == salah && teks_valid_int("00000000000000000001") == salah && teks_valid_int("-00000000000000000001") == salah) {
    cetak(1);
} selain {
    cetak(0);
}
cetak(teks_ke_int("-42"));
cetak(teks_ke_int("-9223372036854775807") - 1);

state sub: teks = teks_potong("halo dunia alir", 5, 5);
cetak_teks(sub);
bebas_teks(sub);

state oob_sub: teks = teks_potong("abc", 1, 9223372036854775807);
cetak_teks(oob_sub);
bebas_teks(oob_sub);

cetak(teks_cari_byte("a/b/c", 47, 0));
cetak(teks_cari_sub("GET /api/stats HTTP/1.1", "/api/", 0));
jika (teks_diawali("HTTP/1.1", "HTTP/1.") && teks_mengandung("/a/../b", "..")) {
    cetak(1);
} selain {
    cetak(0);
}

cetak(teks_hitung_bagian("GET /index.html HTTP/1.1", 32));
state p1: teks = teks_pecah_bagian("GET /index.html HTTP/1.1", 32, 1);
cetak_teks(p1);
bebas_teks(p1);

state tr: teks = teks_trim("  \r\n 77 \t ");
cetak_teks(tr);
bebas_teks(tr);
ALIR

asan_ok=0
printf 'int main(void){return 0;}\n' > "$tmp/probe.c"
if "$cc" -fsanitize=address "$tmp/probe.c" -o "$tmp/probe" 2>/dev/null &&
   "$tmp/probe" >/dev/null 2>&1; then
    asan_ok=1
fi
if [ "$asan_ok" -eq 1 ]; then
    san="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
else
    san="-fsanitize=undefined -fno-omit-frame-pointer -g"
fi

"$compiler" "$tmp/test_stdlib.alir" > "$tmp/test_stdlib.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror $san "$tmp/test_stdlib.c" -o "$tmp/test_stdlib"
out="$("$tmp/test_stdlib" 2>"$tmp/test_stdlib.err")"
if grep -qE "AddressSanitizer|LeakSanitizer|runtime error" "$tmp/test_stdlib.err"; then
    cat "$tmp/test_stdlib.err"
    exit 1
fi
expected=$'0\n123456\n-42\n-9223372036854775808\n1\n-42\n-9223372036854775808\ndunia\nbc\n1\n4\n1\n3\n/index.html\n77'

if [ "$out" != "$expected" ]; then
    echo "FAIL stdlib/teks:"
    diff -u <(printf '%s\n' "$expected") <(printf '%s\n' "$out") || true
    exit 1
fi
echo "PASS stdlib/teks (all checks + UBSan)"
