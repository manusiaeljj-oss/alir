#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

if [ -f "$here/stage0.c" ] && [ -x "$here/stage0" ]; then
    "$here/build.sh" >/dev/null
    compilers="alir-compiler stage0"
else
    "$here/standalone.sh" >/dev/null
    compilers="build/alir-standalone"
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

failures=0
count=0

run_compiler() {
    compiler="$1"
    src="$2"
    out="$3"
    err="$4"
    if [ "$compiler" = stage0 ]; then
        "$here/stage0" "$src" "$out" 2>"$err"
    else
        "$here/$compiler" "$src" >"$out" 2>"$err"
    fi
}

check_accept() {
    name="$1"
    expected="$2"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        if ! run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" \
            "$tmp/$name.$tag.cerr"; then
            echo "FAIL $name/$compiler: rejected"
            cat "$tmp/$name.$tag.cerr"
            failures=$((failures + 1))
            continue
        fi
        if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
            "$tmp/$name.$tag.c" -o "$tmp/$name.$tag" \
            >/dev/null 2>"$tmp/$name.$tag.gcc"; then
            echo "FAIL $name/$compiler: gcc rejected output"
            cat "$tmp/$name.$tag.gcc"
            failures=$((failures + 1))
            continue
        fi
        actual="$("$tmp/$name.$tag")"
        if [ "$actual" != "$expected" ]; then
            echo "FAIL $name/$compiler: got [$actual] want [$expected]"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_reject() {
    name="$1"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        set +e
        run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" \
            "$tmp/$name.$tag.err"
        actual=$?
        set -e
        if [ "$actual" -eq 0 ]; then
            echo "FAIL $name/$compiler: invalid program accepted"
            failures=$((failures + 1))
        elif ! grep -Eqi "type|expect|argument|pointer|syntax|sertakan" \
            "$tmp/$name.$tag.err"; then
            echo "FAIL $name/$compiler: unclear error"
            cat "$tmp/$name.$tag.err"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_runtime_reject() {
    name="$1"
    needle="$2"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in $compilers; do
        count=$((count + 1))
        tag="$(printf '%s' "$compiler" | tr '/' '-')"
        if ! run_compiler "$compiler" "$src" "$tmp/$name.$tag.c" \
            "$tmp/$name.$tag.cerr"; then
            echo "FAIL $name/$compiler: rejected at compile time"
            cat "$tmp/$name.$tag.cerr"
            failures=$((failures + 1))
            continue
        fi
        if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
            "$tmp/$name.$tag.c" -o "$tmp/$name.$tag" \
            >/dev/null 2>"$tmp/$name.$tag.gcc"; then
            echo "FAIL $name/$compiler: gcc rejected output"
            cat "$tmp/$name.$tag.gcc"
            failures=$((failures + 1))
            continue
        fi
        set +e
        "$tmp/$name.$tag" >"$tmp/$name.$tag.out" 2>"$tmp/$name.$tag.err"
        rc=$?
        set -e
        if [ "$rc" -eq 0 ] || ! grep -q "$needle" "$tmp/$name.$tag.err"; then
            echo "FAIL $name/$compiler: rc=$rc expected error [$needle]"
            cat "$tmp/$name.$tag.err"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_accept "ffi-hello" 'Hi
6' <<'ALIR'
sertakan "unistd.h";
ekstern fungsi write(fd: int, buf: ptr, n: int) -> int;

state message: ptr;
state result: int;

message = alok(8);
ptr_set(message, 0, 72);
ptr_set(message, 1, 105);
result = write(1, message, 2);
tulis_byte(10);
bebas(message);
cetak(result + 4);
ALIR

check_accept "ffi-epoll" '0
0
1
1
1
90' <<'ALIR'
sertakan "sys/socket.h";
sertakan "sys/epoll.h";
sertakan "unistd.h";

ekstern fungsi socketpair(domain: int, kind: int, protocol: int, sv: ptr) -> int;
ekstern fungsi epoll_create1(flags: int) -> int;
ekstern fungsi epoll_ctl(epfd: int, op: int, fd: int, ev: ptr) -> int;
ekstern fungsi epoll_wait(epfd: int, evs: ptr, maxev: int, timeout: int) -> int;
ekstern fungsi write(fd: int, buf: ptr, n: int) -> int;
ekstern fungsi read(fd: int, buf: ptr, n: int) -> int;
ekstern fungsi close(fd: int) -> int;

fungsi rd32(pointer: ptr, offset: int) -> int {
    kembali ptr_byte(pointer, offset) + ptr_byte(pointer, offset + 1) * 256 + ptr_byte(pointer, offset + 2) * 65536 + ptr_byte(pointer, offset + 3) * 16777216;
}

state fds: ptr;
state event: ptr;
state ready: ptr;
state left: int;
state right: int;
state epoll: int;
state buffer: ptr;

fds = alok(16);
event = alok(16);
ready = alok(64);
buffer = alok(8);

cetak(socketpair(1, 1, 0, fds));
left = rd32(fds, 0);
right = rd32(fds, 4);
epoll = epoll_create1(0);
ptr_set(event, 0, 1);
ptr_set(event, 1, 0);
ptr_set(event, 2, 0);
ptr_set(event, 3, 0);
cetak(epoll_ctl(epoll, 1, left, event));
ptr_set(buffer, 0, 90);
cetak(write(right, buffer, 1));
cetak(epoll_wait(epoll, ready, 1, 1000));
ptr_set(buffer, 0, 0);
cetak(read(left, buffer, 1));
cetak(ptr_byte(buffer, 0));

close(left);
close(right);
close(epoll);
bebas(fds);
bebas(event);
bebas(ready);
bebas(buffer);
ALIR

check_accept "ptr-boundary-ok" '255' <<'ALIR'
state p: ptr;
p = alok(4);
ptr_set(p, 3, 255);
cetak(ptr_byte(p, 3));
bebas(p);
ALIR

check_runtime_reject "ptr-set-oob" "alir: ptr_set di luar batas" <<'ALIR'
state p: ptr;
p = alok(4);
ptr_set(p, 4, 1);
ALIR

check_runtime_reject "ptr-byte-oob" "alir: ptr_byte di luar batas" <<'ALIR'
state p: ptr;
p = alok(4);
cetak(ptr_byte(p, 4));
ALIR

check_runtime_reject "ptr-zero-size-oob" "alir: ptr_byte di luar batas" <<'ALIR'
state p: ptr;
p = alok(0);
cetak(ptr_byte(p, 0));
ALIR

check_runtime_reject "ptr-use-after-free" "alir: ptr_byte pada pointer yang sudah dibebaskan" <<'ALIR'
state p: ptr;
state q: ptr;
p = alok(4);
q = p;
bebas(p);
cetak(ptr_byte(q, 0));
ALIR

check_runtime_reject "ptr-alias-set-after-free" "alir: ptr_set pada pointer yang sudah dibebaskan" <<'ALIR'
state p: ptr;
state q: ptr;
p = alok(4);
q = p;
bebas(p);
ptr_set(q, 0, 1);
ALIR

check_runtime_reject "ptr-double-free" "alir: bebas pada pointer yang sudah dibebaskan" <<'ALIR'
state p: ptr;
state q: ptr;
p = alok(4);
q = p;
bebas(p);
bebas(q);
ALIR

# ABA is a documented boundary of raw-address metadata.  These tests are built
# without ASan because its quarantine normally keeps freed blocks from being
# reused; the normal allocator reuses the address here, so the stale alias sees
# the new allocation.  Update these tests if handles gain generation tags.
check_accept "ptr-aba-alias-after-reuse" '65
66' <<'ALIR'
state p: ptr;
state q: ptr;
p = alok(4);
q = p;
bebas(p);
p = alok(4);
ptr_set(p, 0, 65);
cetak(ptr_byte(q, 0));
ptr_set(q, 1, 66);
cetak(ptr_byte(p, 1));
bebas(p);
ALIR

check_accept "ffi-int-signext" '-1
1' <<'ALIR'
sertakan "unistd.h";
ekstern fungsi close(fd: int) -> int;
state r: int;
r = close(-1);
cetak(r);
jika (r < 0) {
    cetak(1);
} selain {
    cetak(0);
}
ALIR

check_reject "ffi-include-injection" <<'ALIR'
sertakan "stdio.h>\n#include <stdlib.h>\n__attribute__((constructor)) static void pwn(void){ puts(\"PWNED\"); }\n//";
cetak(1);
ALIR

check_reject "ffi-bad-arg" <<'ALIR'
ekstern fungsi write(fd: int, buf: ptr, n: int) -> int;
state data: ptr;
data = alok(8);
write(1, 5, 1);
ALIR

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count ffi checks failed" >&2
    exit 1
fi
echo "all $count ffi checks passed"
