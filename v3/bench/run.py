#!/usr/bin/env python3
"""Benchmark Alir v3: jalur C (--emit-c + cc) dan interpreter referensi."""
import os
import resource
import shutil
import subprocess
import sys
import tempfile
import time

here = os.path.dirname(os.path.abspath(__file__))
v3 = os.path.dirname(here)
bin_path = os.environ.get("ALIR_BIN", os.path.join(v3, "build", "alir-v3"))
cc = os.environ.get("CC", "cc")
names = ["gabung_loop", "panggil_teks_kecil", "panggil_array_lokal",
         "array_isi_jumlah", "struct_loop", "fib40",
         "loop_fungsi_teks", "loop_fungsi_bersarang", "baseline_kosong"]
if len(sys.argv) > 1:
    names = sys.argv[1:]
interp_kb = int(os.environ.get("ALIR_BENCH_INTERP_LIMIT_KB", "1500000"))
timeout = float(os.environ.get("ALIR_BENCH_TIMEOUT", "20"))

def parse_stats(line):
    data = {}
    for part in line.split()[1:]:
        if "=" in part:
            k, v = part.split("=", 1)
            if v.isdigit():
                data[k] = int(v)
    return data


def run_measured(argv, limit_kb=None):
    def pre():
        if limit_kb:
            b = limit_kb * 1024
            resource.setrlimit(resource.RLIMIT_DATA, (b, b))
    t0 = time.perf_counter()
    p = subprocess.Popen(argv, stdout=subprocess.DEVNULL,
                         stderr=(subprocess.PIPE if limit_kb is None else subprocess.DEVNULL),
                         preexec_fn=pre if limit_kb else None)
    status = "ok"
    rss = 0
    st = 0
    ru = None
    while True:
        pid, st, ru = os.wait4(p.pid, os.WNOHANG)
        if pid != 0:
            break
        if time.perf_counter() - t0 > timeout:
            p.kill()
            _, st, ru = os.wait4(p.pid, 0)
            status = "timeout"
            break
        time.sleep(0.01)
    if status == "ok":
        if os.WIFSIGNALED(st):
            status = "sinyal %d" % os.WTERMSIG(st)
        elif os.WEXITSTATUS(st) != 0:
            status = "exit %d" % os.WEXITSTATUS(st)
    rss = ru.ru_maxrss if ru is not None else 0
    stats = ""
    if limit_kb is None and p.stderr is not None:
        err = p.stderr.read().decode("utf-8", "replace")
        for line in err.splitlines():
            if line.startswith("alir-stats:"):
                data = parse_stats(line)
                stats = " ".join("%s=%d" % (k, data[k]) for k in
                                 ("obj", "cell", "sbyte", "sinfo", "rewind",
                                  "reclaimed_bytes") if k in data)
    dt = time.perf_counter() - t0
    return dt, rss, status, stats

print("%-22s %10s %12s %-10s %10s %12s %-10s  %s" %
      ("benchmark", "C dtk", "C maxrss KiB", "C status",
       "interp dtk", "interp KiB", "interp status", "C stats"))
for name in names:
    src = os.path.join(here, name + ".alir")
    tmp = tempfile.mkdtemp(prefix="alir-bench-")
    try:
        cfile = os.path.join(tmp, name + ".c")
        exe = os.path.join(tmp, name)
        with open(cfile, "wb") as f:
            r = subprocess.run([bin_path, "--mem-stats", "--emit-c", src], stdout=f,
                               stderr=subprocess.DEVNULL)
        if r.returncode != 0:
            print("%-22s gagal emit-c" % name)
            continue
        subprocess.run([cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", cfile, "-o", exe],
                       check=True, stderr=subprocess.DEVNULL)
        cdt, crss, cst, cstats = run_measured([exe], None)
        # interpreter: pakai batas data agar benchmark raksasa tidak OOM sistem
        idt, irss, ist, _ = run_measured([bin_path, src], interp_kb)
        print("%-22s %10.4f %12d %-10s %10.4f %12d %-10s  %s" %
              (name, cdt, crss, cst, idt, irss, ist, cstats))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
