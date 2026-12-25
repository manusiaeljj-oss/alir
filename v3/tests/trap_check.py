#!/usr/bin/env python3
"""Uji trap pembersihan berkas sementara v3/alir saat menerima SIGINT."""
import os
import signal
import stat
import subprocess
import sys
import tempfile
import time

alir_wrapper = sys.argv[1]
compiler_bin = sys.argv[2]

base = tempfile.mkdtemp(prefix="alir-trap-")
try:
    tdir = os.path.join(base, "tmp")
    bdir = os.path.join(base, "bin")
    os.mkdir(tdir)
    os.mkdir(bdir)
    fake_cc = os.path.join(bdir, "cc")
    with open(fake_cc, "w") as f:
        f.write("#!/bin/sh\nsleep 30\n")
    os.chmod(fake_cc, 0o755)
    src = os.path.join(base, "prog.alir")
    with open(src, "w") as f:
        f.write("cetak(42);\n")
    env = os.environ.copy()
    env["TMPDIR"] = tdir
    env["PATH"] = bdir + ":" + env.get("PATH", "")
    env["ALIR_BIN"] = compiler_bin
    # Paksa wrapper memakai cc palsu di PATH; jangan mewarisi CC matriks CI
    # (mis. CC=clang) yang akan mengompilasi sungguhan dan meninggalkan .o.
    env["CC"] = fake_cc
    p = subprocess.Popen([alir_wrapper, "run", src], env=env,
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                         start_new_session=True)
    # tunggu berkas sementara muncul
    deadline = time.time() + 5
    found = False
    while time.time() < deadline:
        if os.listdir(tdir):
            found = True
            break
        if p.poll() is not None:
            break
        time.sleep(0.02)
    if not found:
        p.kill()
        print("trap-check: berkas sementara tidak muncul", file=sys.stderr)
        sys.exit(1)
    os.killpg(p.pid, signal.SIGINT)
    try:
        p.wait(timeout=5)
    except subprocess.TimeoutExpired:
        os.killpg(p.pid, signal.SIGKILL)
        p.wait()
        print("trap-check: wrapper tidak berhenti setelah SIGINT", file=sys.stderr)
        sys.exit(1)
    time.sleep(0.1)
    left = sorted(os.listdir(tdir))
    if left:
        print("trap-check: berkas tertinggal: %r" % left, file=sys.stderr)
        sys.exit(1)
    print("trap-check: OK")
finally:
    import shutil
    shutil.rmtree(base, ignore_errors=True)
