#!/usr/bin/env python3
"""Benchmark v3.7: daftar_int/daftar_float 10^6, perakit 1/16 MiB, JSON 1000 item."""
import os, resource, shutil, subprocess, sys, tempfile, time
here = os.path.dirname(os.path.abspath(__file__))
v3 = os.path.dirname(here)
alir = os.environ.get("ALIR_BIN", os.path.join(v3, "build", "alir-v3"))
cc = os.environ.get("CC", "cc")
names = sys.argv[1:] or ["daftar_int_1e6", "daftar_float_1e6", "perakit_1m", "perakit_16m"]
def run(src, stats=False):
    tmp = tempfile.mkdtemp(prefix="alir-v37-")
    try:
        c = os.path.join(tmp, "p.c"); exe = os.path.join(tmp, "p")
        args = [alir]
        if stats: args.append("--mem-stats")
        args += ["--emit-c", src]
        with open(c, "wb") as f:
            r = subprocess.run(args, stdout=f, stderr=subprocess.PIPE)
        if r.returncode != 0: raise RuntimeError(r.stderr.decode()[:200])
        subprocess.run([cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", c, "-o", exe],
                       check=True, stderr=subprocess.DEVNULL)
        t0 = time.perf_counter()
        p = subprocess.run([exe], capture_output=True, timeout=120)
        dt = time.perf_counter() - t0
        if p.returncode != 0: raise RuntimeError(p.stderr.decode()[:200])
        line = ""
        for l in p.stderr.decode().splitlines():
            if l.startswith("alir-stats:"): line = l
        return dt, line, p.stdout.decode().strip().replace("\n", " ")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
for n in names:
    src = os.path.join(here, n + ".alir")
    dt, st, out = run(src, True)
    print("%-18s %.4fs  %s  out=%s" % (n, dt, st, out))
