#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cc="${CC:-gcc}"
compiler="$root/selfhost/build/alir-standalone"
requests="${STRESS_REQUESTS:-1000}"

if [ ! -x "$compiler" ]; then
    "$root/selfhost/standalone.sh" >/dev/null
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# Probe whether ASan can map shadow memory on this host; fall back to UBSan.
asan_ok=0
printf 'int main(void){return 0;}\n' > "$tmp/probe.c"
if "$cc" -fsanitize=address "$tmp/probe.c" -o "$tmp/probe" 2>/dev/null &&
   "$tmp/probe" >/dev/null 2>&1; then
    asan_ok=1
fi
if [ "$asan_ok" -eq 1 ]; then
    san="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
    san_label="ASan + UBSan"
else
    san="-fsanitize=undefined -fno-omit-frame-pointer -g"
    san_label="UBSan (ASan unavailable on this host)"
    echo "NOTE: AddressSanitizer unavailable on this host; running UBSan + RSS audit"
fi

echo "=== Build Tahap 1 (Echo) & Tahap 2-4 (HTTP Server) ==="
"$compiler" "$here/tahap1_echo.alir" > "$tmp/echo.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror $san -I"$here" "$tmp/echo.c" -o "$tmp/echo_san"

# Pastikan impor relatif "../../stdlib/teks.alir" konsisten dari root repo maupun dari folder examples/http-server/.
(cd "$root" && "$compiler" "examples/http-server/http_server.alir" > "$tmp/http_from_root.c")
(cd "$here" && "$compiler" "http_server.alir" > "$tmp/http_from_sub.c")
if ! cmp -s "$tmp/http_from_root.c" "$tmp/http_from_sub.c"; then
    echo "FAIL: relative import output differs between root and examples/http-server"
    exit 1
fi
cp "$tmp/http_from_root.c" "$tmp/http_default.c"
"$compiler" --fast "$here/http_server.alir" > "$tmp/http_fast.c"

"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I"$here" "$tmp/http_default.c" -o "$tmp/http_default"
"$cc" -std=c11 -O3 -Wall -Wextra -Werror -I"$here" "$tmp/http_fast.c" -o "$tmp/http_fast"
"$cc" -std=c11 -O1 -Wall -Wextra -Werror $san -I"$here" "$tmp/http_default.c" -o "$tmp/http_san"

wait_ready() {
    local err_file="$1"
    local prefix="$2"
    local pid="$3"
    local port=""
    for _ in $(seq 1 100); do
        if ! kill -0 "$pid" 2>/dev/null; then
            echo "FAIL: server exited early" >&2
            cat "$err_file" >&2
            exit 1
        fi
        if grep -q "^$prefix " "$err_file" 2>/dev/null; then
            port="$(awk -v p="$prefix" '$1 == p { print $2; exit }' "$err_file")"
            if [ -n "$port" ]; then
                printf '%s' "$port"
                return 0
            fi
        fi
        sleep 0.05
    done
    echo "FAIL: timeout waiting for $prefix" >&2
    cat "$err_file" >&2
    kill "$pid" 2>/dev/null || true
    exit 1
}

echo "=== Test Tahap 1: TCP Echo Server ==="
"$tmp/echo_san" 0 1 >"$tmp/echo.out" 2>"$tmp/echo.err" &
echo_pid=$!
echo_port="$(wait_ready "$tmp/echo.err" "ECHO_READY" "$echo_pid")"
echo_reply="$(python3 - "$echo_port" <<'PY'
import socket, sys
port = int(sys.argv[1])
with socket.create_connection(("127.0.0.1", port), timeout=5) as s:
    s.sendall(b"halo-alir-tcp")
    s.shutdown(socket.SHUT_WR)
    data = s.recv(1024)
print(data.decode())
PY
)"
wait "$echo_pid"
if [ "$echo_reply" != "halo-alir-tcp" ]; then
    echo "FAIL tahap1_echo: got [$echo_reply]"
    exit 1
fi
if grep -qE "AddressSanitizer|runtime error" "$tmp/echo.err"; then
    cat "$tmp/echo.err"
    exit 1
fi
echo "PASS Tahap 1 TCP Echo (port=$echo_port)"

echo "=== Test Tahap 2-4: Parser, Static File, Traversal Guard, REST API ==="
mkdir -p "$tmp/docroot"
cp "$here/public/index.html" "$tmp/docroot/index.html"
printf 'bukan-html\n' > "$tmp/docroot/data.html.txt"
"$tmp/http_san" 0 34 "$tmp/docroot" >"$tmp/http_func.out" 2>"$tmp/http_func.err" &
func_pid=$!
func_port="$(wait_ready "$tmp/http_func.err" "HTTP_READY" "$func_pid")"

# Verifikasi langsung memakai curl (GET, traversal guard, POST, REST JSON)
curl -fsS "http://127.0.0.1:${func_port}/index.html" | grep -q "Alir v0.2.8 HTTP Server"
code_trav="$(curl -s -o /dev/null -w "%{http_code}" --path-as-is "http://127.0.0.1:${func_port}/../README.md")"
if [ "$code_trav" != "403" ]; then
    echo "FAIL curl traversal: expected 403, got $code_trav"
    exit 1
fi
curl -fsS -X POST -d "5" "http://127.0.0.1:${func_port}/api/tambah" | grep -q '"nilai_terakhir":5'
curl -fsS "http://127.0.0.1:${func_port}/api/stats" | grep -q '"total_request":4'
echo "PASS curl integration checks (4/4)"

python3 - "$func_port" <<'PY'
import http.client, socket, sys

port = int(sys.argv[1])

def raw_req(payload: bytes):
    with socket.create_connection(("127.0.0.1", port), timeout=5) as s:
        s.sendall(payload)
        chunks = []
        while True:
            d = s.recv(4096)
            if not d:
                break
            chunks.append(d)
    return b"".join(chunks).decode("utf-8", errors="replace")

# 1. GET /index.html -> 200 OK
r1 = raw_req(b"GET /index.html HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 200 OK" in r1 and "Alir v0.2.8 HTTP Server" in r1, r1

# 2. GET / -> 200 OK (index.html)
r2 = raw_req(b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 200 OK" in r2 and "Content-Length:" in r2, r2

# 3. Path traversal blocked -> 403 Forbidden
r3 = raw_req(b"GET /../README.md HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 403 Forbidden" in r3, r3

# 4. Missing file -> 404 Not Found
r4 = raw_req(b"GET /tidak-ada.html HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 404 Not Found" in r4, r4

# 5. Malformed request -> 400 Bad Request
r5 = raw_req(b"INVALID_REQUEST\r\n\r\n")
assert "HTTP/1.1 400 Bad Request" in r5, r5

# 6. Unsupported method -> 405 Method Not Allowed
r6 = raw_req(b"DELETE /index.html HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 405 Method Not Allowed" in r6, r6

# 7. POST /api/tambah (format lama + JSON valid + JSON rusak) + GET /api/stats
r7 = raw_req(b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: 2\r\n\r\n15")
assert "HTTP/1.1 200 OK" in r7 and '"jumlah_item":2' in r7 and '"nilai_terakhir":15' in r7, r7

r8 = raw_req(b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: 8\r\n\r\nnilai=27")
assert "HTTP/1.1 200 OK" in r8 and '"jumlah_item":3' in r8 and '"nilai_terakhir":27' in r8, r8

r_json1 = raw_req(b'POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: 13\r\n\r\n{"nilai": 42}')
assert "HTTP/1.1 200 OK" in r_json1 and '"ok":true' in r_json1 and '"jumlah_item":4' in r_json1 and '"nilai_terakhir":42' in r_json1, r_json1

r_json_bad1 = raw_req(b'POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: 15\r\n\r\n{"nilai":"abc"}')
assert "HTTP/1.1 400 Bad Request" in r_json_bad1 and '"ok":false' in r_json_bad1, r_json_bad1

r_json_bad2 = raw_req(b'POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: 6\r\n\r\n{rusak')
assert "HTTP/1.1 400 Bad Request" in r_json_bad2 and '"ok":false' in r_json_bad2, r_json_bad2

r9 = raw_req(b"GET /api/stats HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 200 OK" in r9 and '"total_request":15' in r9 and '"jumlah_item":4' in r9 and '"total_nilai":89' in r9, r9

# 8. Negative Content-Length -> 400 Bad Request
r10 = raw_req(b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: -5\r\n\r\n")
assert "HTTP/1.1 400 Bad Request" in r10, r10

# 9. Oversized Content-Length -> 413 Payload Too Large
r11 = raw_req(b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: 99999\r\n\r\n")
assert "HTTP/1.1 413 Payload Too Large" in r11, r11

# 9b. Duplicate Content-Length (same or mixed case) -> 400 Bad Request (RFC 9112)
r_dup1 = raw_req(b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: 2\r\nContent-Length: 2\r\n\r\n15")
assert "HTTP/1.1 400 Bad Request" in r_dup1, r_dup1
r_dup2 = raw_req(b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: 2\r\ncontent-length: 3\r\n\r\n15")
assert "HTTP/1.1 400 Bad Request" in r_dup2, r_dup2

# 10. Giant values are rejected without corrupting accumulator; server stays up.
body_huge = b"nilai=9223372036854775807"
req_huge = (b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: "
            + str(len(body_huge)).encode() + b"\r\n\r\n" + body_huge)
r12 = raw_req(req_huge)
assert "HTTP/1.1 400 Bad Request" in r12 and \
    "nilai di luar rentang yang diizinkan" in r12, r12
r13 = raw_req(req_huge)
assert "HTTP/1.1 400 Bad Request" in r13 and \
    "nilai di luar rentang yang diizinkan" in r13, r13
r14 = raw_req(b"GET /api/stats HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 200 OK" in r14 and '"jumlah_item":4' in r14 and \
    '"total_nilai":89' in r14, r14

def raw_req_eof(payload: bytes):
    with socket.create_connection(("127.0.0.1", port), timeout=5) as s:
        s.sendall(payload)
        s.shutdown(socket.SHUT_WR)
        chunks = []
        while True:
            d = s.recv(4096)
            if not d:
                break
            chunks.append(d)
    return b"".join(chunks).decode("utf-8", errors="replace")

# 11. Body terpotong sebelum Content-Length terpenuhi -> 400, tanpa mutasi state
r_trunc = raw_req_eof(
    b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\n\r\n1")
assert "HTTP/1.1 400 Bad Request" in r_trunc, r_trunc
r_trunc_hdr = raw_req_eof(b"GET /index.html HTTP/1.1\r\nHost: local")
assert "HTTP/1.1 400 Bad Request" in r_trunc_hdr, r_trunc_hdr

# 12. Body tanpa Content-Length tidak boleh dianggap body request
r_nocl = raw_req(b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\n\r\n5")
assert "HTTP/1.1 400 Bad Request" in r_nocl and \
    '"nilai harus integer"' in r_nocl, r_nocl

# 13. Byte setelah Content-Length (pipelining) tidak boleh ikut diproses
r_pipe = raw_req(
    b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Length: 1\r\n\r\n5"
    b"GET /api/stats HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 200 OK" in r_pipe and r_pipe.count("HTTP/1.1 ") == 1 and \
    '"nilai_terakhir":5' in r_pipe, r_pipe

# 14. Header LF-only + body berisi CRLFCRLF tetap di-framing dengan benar
r_lf = raw_req(
    b"POST /api/tambah HTTP/1.1\nHost: localhost\nContent-Length: 5\n\n9\r\n\r\n")
assert "HTTP/1.1 200 OK" in r_lf and '"nilai_terakhir":9' in r_lf, r_lf

# 15. Versi HTTP tidak valid / ekor versi ditolak
r_ver1 = raw_req(b"GET /index.html HTTP/1.\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 400 Bad Request" in r_ver1, r_ver1
r_ver2 = raw_req(b"GET /index.html HTTP/1.1extra\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 400 Bad Request" in r_ver2, r_ver2

# 16. Transfer-Encoding (chunked tidak didukung) ditolak 400, termasuk ganda dengan CL
r_te = raw_req(
    b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n"
    b"5\r\n1\r\n0\r\n\r\n")
assert "HTTP/1.1 400 Bad Request" in r_te, r_te
r_tecl = raw_req(
    b"POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n"
    b"Content-Length: 1\r\n\r\n5")
assert "HTTP/1.1 400 Bad Request" in r_tecl, r_tecl

# 17. Content-Type ditentukan dari akhiran path, bukan substring ".html"
r_type = raw_req(b"GET /data.html.txt HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 200 OK" in r_type and \
    "Content-Type: text/plain; charset=utf-8" in r_type, r_type

# 18. Statistik akhir: hanya request valid yang dihitung; total_request termasuk GET ini
r_final = raw_req(b"GET /api/stats HTTP/1.1\r\nHost: localhost\r\n\r\n")
assert "HTTP/1.1 200 OK" in r_final and '"total_request":23' in r_final and \
    '"jumlah_item":6' in r_final and '"total_nilai":103' in r_final, r_final

print("PASS functional assertions (30/30 HTTP cases)")
PY

wait "$func_pid"
if grep -qE "AddressSanitizer|runtime error" "$tmp/http_func.err"; then
    cat "$tmp/http_func.err"
    exit 1
fi
echo "PASS $san_label functional run"

run_stress() {
    local label="$1"
    local bin="$2"
    local nreq="$3"
    local errf="$tmp/stress_${label}.err"
    local outf="$tmp/stress_${label}.out"

    # ASan's default quarantine intentionally retains freed chunks and makes
    # VmRSS grow by several MB over a request loop. Disable only that quarantine
    # for the sanitizer stress run; LeakSanitizer still checks real leaks at exit.
    local rss_limit=256
    if [ "$label" = "sanitizer" ]; then
        rss_limit=1024
        ASAN_OPTIONS="quarantine_size_mb=0${ASAN_OPTIONS:+:$ASAN_OPTIONS}" \
            "$bin" 0 "$nreq" "$here/public" >"$outf" 2>"$errf" &
    else
        "$bin" 0 "$nreq" "$here/public" >"$outf" 2>"$errf" &
    fi
    local spid=$!
    local sport
    sport="$(wait_ready "$errf" "HTTP_READY" "$spid")"

    python3 - "$sport" "$nreq" "$spid" "$label" "$rss_limit" <<'PY'
import os, socket, sys, time

port = int(sys.argv[1])
nreq = int(sys.argv[2])
pid = int(sys.argv[3])
label = sys.argv[4]
rss_limit = int(sys.argv[5])

def read_rss_kb(p):
    try:
        with open(f"/proc/{p}/status", "r") as f:
            for line in f:
                if line.startswith("VmRSS:"):
                    return int(line.split()[1])
    except OSError:
        return -1
    return -1

rss_warm = read_rss_kb(pid)
rss_mid = rss_warm
rss_end = rss_warm
t0 = time.perf_counter()

for i in range(nreq):
    # Baseline diambil di tengah loop, setelah pemanasan (alokasi buffer,
    # tabel metadata runtime, heap ASan). Baseline di request ke-50 terlalu
    # awal: pada 1000 request RSS sanitizer naik 12->16 MB hanya karena
    # pemanasan, lalu hampir datar (16,3 MB pada 1000 request vs 16,8 MB
    # pada 4000 request). Kebocoran linier tetap terdeteksi lewat selisih
    # paruh kedua loop.
    if i == nreq // 2:
        rss_warm = read_rss_kb(pid)
    if i == nreq // 2:
        rss_mid = read_rss_kb(pid)
    if i == nreq - 1:
        rss_end = read_rss_kb(pid)
    if i % 3 == 0:
        req = b"GET /api/stats HTTP/1.1\r\nHost: localhost\r\n\r\n"
    elif i % 3 == 1:
        req = b'POST /api/tambah HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: 12\r\n\r\n{"nilai":10}'
    else:
        req = b"GET /index.html HTTP/1.1\r\nHost: localhost\r\n\r\n"
    with socket.create_connection(("127.0.0.1", port), timeout=5) as s:
        s.sendall(req)
        buf = []
        while True:
            d = s.recv(4096)
            if not d:
                break
            buf.append(d)
    resp = b"".join(buf)
    assert b"HTTP/1.1 200 OK" in resp, f"req {i} failed: {resp!r}"

dt = time.perf_counter() - t0
print(f"STRESS {label}: {nreq} req in {dt:.3f}s ({nreq/dt:.1f} req/s), VmRSS warm={rss_warm}kB mid={rss_mid}kB end={rss_end}kB")
assert rss_warm > 0 and rss_end > 0 and (rss_end - rss_warm) <= rss_limit, \
    f"RSS grew: {rss_warm} -> {rss_end} kB (limit {rss_limit} kB)"
PY

    wait "$spid"
    if grep -qE "AddressSanitizer|LeakSanitizer|runtime error" "$errf"; then
        echo "FAIL stress $label: sanitizer report"
        cat "$errf"
        exit 1
    fi
}

echo "=== Test Tahap 6: Total Per-Connection Deadline (Slowloris) ==="
"$tmp/http_default" 0 1 "$here/public" 500 >"$tmp/http_deadline.out" 2>"$tmp/http_deadline.err" &
deadline_pid=$!
deadline_port="$(wait_ready "$tmp/http_deadline.err" "HTTP_READY" "$deadline_pid")"

python3 - "$deadline_port" <<'PY'
import socket, sys, time

port = int(sys.argv[1])
start = time.monotonic()
closed = False
with socket.create_connection(("127.0.0.1", port), timeout=5) as s:
    s.settimeout(0.05)
    s.sendall(b"GET / HTTP/1.1\r\nHost: local")
    deadline = start + 3.0
    while time.monotonic() < deadline:
        try:
            s.sendall(b"X")
        except (BrokenPipeError, ConnectionResetError, OSError):
            closed = True
            break
        try:
            data = s.recv(16)
            if data == b"":
                closed = True
                break
        except socket.timeout:
            pass
        except (ConnectionResetError, OSError):
            closed = True
            break
        time.sleep(0.05)
elapsed = time.monotonic() - start
assert closed, f"slowloris client was not disconnected within {elapsed:.2f}s"
assert elapsed < 2.0, f"total connection deadline not enforced: {elapsed:.2f}s"
print(f"PASS slowloris total deadline ({elapsed:.2f}s with 500ms budget)")
PY

wait "$deadline_pid"
if grep -qE "AddressSanitizer|runtime error" "$tmp/http_deadline.err"; then
    cat "$tmp/http_deadline.err"
    exit 1
fi

echo "=== Test Tahap 5: Stress Test ($requests request) & Audit ==="
run_stress "sanitizer" "$tmp/http_san" "$requests"
run_stress "default" "$tmp/http_default" "$requests"
run_stress "fast" "$tmp/http_fast" "$requests"

echo "ALL HTTP SERVER & STRESS TESTS PASSED"
