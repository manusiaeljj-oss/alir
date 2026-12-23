#!/usr/bin/env python3
"""Profil self-host v3: top-N fungsi (nama Alir) + waktu per fase.

Jalur utama memakai `-pg` + `gprof`. Bila toolchain tidak mendukung `-pg`
(mis. Termux/clang tanpa gprof), fallback memakai `-fprofile-instr-generate`
+ `llvm-profdata` untuk peringkat jumlah pemanggilan, tetap dengan nama Alir.
"""
import os
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

here = os.path.dirname(os.path.abspath(__file__))
v3 = os.path.dirname(here)
cc = os.environ.get("CC", "cc")
runs = int(os.environ.get("PROFILE_RUNS", "3"))
topn = int(os.environ.get("PROFILE_TOP", "25"))
src = os.path.join(v3, "compiler.alir")
build = os.path.join(v3, "build")
os.makedirs(build, exist_ok=True)


def run(cmd, **kw):
    return subprocess.run(cmd, cwd=v3, **kw)


def compile_bin(out, extra):
    cmd = [cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"] + extra + [
        os.path.join(v3, "compiler.c"), "-o", out]
    r = run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return r.returncode == 0, r.stderr.decode("utf-8", "replace")


def fn_names(bin_path):
    """Peta alir_fN -> nama Alir dari --explain-memory (urutan baris IR)."""
    r = run([bin_path, "--kompat-v02", "--explain-memory", "compiler.alir"],
            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    names = {}
    if r.returncode != 0:
        return names
    for line in r.stdout.decode("utf-8", "replace").splitlines():
        m = re.search(r"\[([^\]]+)\]\s*$", line)
        if line.startswith("frame watermark:") and m:
            names[len(names)] = m.group(1)
    return names


def map_name(sym, names):
    m = re.search(r"\balir_f(\d+)\b", sym)
    if m:
        idx = int(m.group(1))
        return names.get(idx, sym)
    return sym


def profile_gprof(bin_path, tmp):
    r = run([bin_path, "--kompat-v02", "--emit-c", "compiler.alir"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if r.returncode != 0:
        return None, "self-host gagal"
    gmon = os.path.join(v3, "gmon.out")
    if not os.path.exists(gmon):
        return None, "gmon.out tidak terbentuk"
    if not shutil.which("gprof"):
        os.unlink(gmon)
        return None, "gprof tidak tersedia"
    r = run(["gprof", "-b", bin_path, gmon], stdout=subprocess.PIPE,
            stderr=subprocess.PIPE)
    try:
        os.unlink(gmon)
    except OSError:
        pass
    if r.returncode != 0:
        return None, "gprof gagal"
    return r.stdout.decode("utf-8", "replace"), None


def parse_gprof(text, names):
    rows = []
    started = False
    for line in text.splitlines():
        if re.match(r"\s*%\s+time", line):
            started = True
            continue
        if not started:
            continue
        if not line.strip():
            if rows:
                break
            continue
        m = re.match(r"\s*([0-9.]+)\s+([0-9.]+)\s+([0-9.]+)\s+([0-9.]+)?\s*([A-Za-z_][A-Za-z0-9_]*)", line)
        if not m:
            continue
        # Format gprof: %time self children calls name (calls can be absent)
        parts = line.split()
        if len(parts) >= 5:
            pct = float(parts[0])
            self_s = float(parts[1])
            name = parts[-1]
            rows.append((pct, self_s, map_name(name, names), name))
    return rows


def profile_fallback(fast_bin, tmp):
    """Fallback: jumlah pemanggilan via profile-instr-generate."""
    profraw = os.path.join(tmp, "profraw")
    profdata = os.path.join(tmp, "profdata")
    env = os.environ.copy()
    env["LLVM_PROFILE_FILE"] = profraw
    r = run([fast_bin, "--kompat-v02", "--emit-c", "compiler.alir"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
    if r.returncode != 0 or not os.path.exists(profraw):
        return None, "instrumentasi profil tidak menghasilkan data"
    if not shutil.which("llvm-profdata"):
        return None, "llvm-profdata tidak tersedia"
    r = run(["llvm-profdata", "merge", "-sparse", profraw, "-o", profdata],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode != 0:
        return None, "llvm-profdata merge gagal"
    r = run(["llvm-profdata", "show", "--all-functions", profdata],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode != 0:
        return None, "llvm-profdata show gagal"
    rows = []
    cur = None
    for line in r.stdout.decode("utf-8", "replace").splitlines():
        m = re.match(r"\s+([^:]+(?::[^:]+)?):\s*$", line)
        if m and not line.strip().startswith(("Hash", "Counters", "Function count")):
            cur = m.group(1).strip()
            continue
        m = re.match(r"\s+Function count:\s*(\d+)", line)
        if m and cur:
            rows.append((int(m.group(1)), cur))
            cur = None
    return rows, None


def phase_times(bin_path):
    modes = [
        ("tokens", ["--tokens"]),
        ("parse", ["--parse"]),
        ("typecheck", ["--typecheck"]),
        ("dump-ir --no-opt", ["--no-opt", "--dump-ir"]),
        ("dump-ir", ["--dump-ir"]),
        ("no-opt --emit-c", ["--no-opt", "--emit-c"]),
        ("emit-c", ["--emit-c"]),
    ]
    out = []
    for label, args in modes:
        vals = []
        for _ in range(runs):
            t0 = time.perf_counter()
            r = run([bin_path, "--kompat-v02"] + args + ["compiler.alir"],
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if r.returncode != 0:
                vals = []
                break
            vals.append((time.perf_counter() - t0) * 1000.0)
        if vals:
            out.append((label, statistics.median(vals)))
    return out


def main():
    tmp = tempfile.mkdtemp(prefix="alir-profile-")
    fast = os.path.join(build, "alir-profile-fast")
    ok, err = compile_bin(fast, [])
    if not ok:
        print("profile: gagal build compiler.c:\n" + err, file=sys.stderr)
        return 1
    names = fn_names(fast)
    print("profile: compiler.c -O2, %d fungsi Alir, %d run/fase" %
          (len(names), runs))
    print("== waktu per fase (median, ms) ==")
    phases = phase_times(fast)
    prev = None
    for label, ms in phases:
        delta = "" if prev is None else "  (+%.1f)" % (ms - prev)
        print("  %-18s %8.1f ms%s" % (label, ms, delta))
        prev = ms
    if phases:
        print("  fase optimizer (dump-ir - dump-ir --no-opt) = %.1f ms" %
              max(0.0, dict(phases).get("dump-ir", 0.0) -
                  dict(phases).get("dump-ir --no-opt", 0.0)))

    print("== top-%d fungsi (nama Alir) ==" % topn)
    pg = os.path.join(build, "alir-profile-pg")
    okpg, _ = compile_bin(pg, ["-pg"])
    if okpg:
        text, err = profile_gprof(pg, tmp)
        if text:
            rows = parse_gprof(text, names)
            if rows:
                for pct, self_s, name, raw in rows[:topn]:
                    print("  %6.2f%%  %8.3fs  %s" % (pct, self_s, name))
                shutil.rmtree(tmp, ignore_errors=True)
                return 0
        print("profile: -pg/gprof tidak tersedia (%s); fallback call-count" %
              (err or "kosong"), file=sys.stderr)
    else:
        print("profile: -pg tidak dapat ditautkan; fallback call-count",
              file=sys.stderr)
    # Fallback builds an instrumented copy of compiler.c.
    cov = os.path.join(build, "alir-profile-cov")
    okcov, _ = compile_bin(cov, ["-fprofile-instr-generate"])
    if not okcov:
        print("profile: fallback instrumentasi juga tidak tersedia",
              file=sys.stderr)
        shutil.rmtree(tmp, ignore_errors=True)
        return 0
    rows, err = profile_fallback(cov, tmp)
    if not rows:
        print("profile: fallback gagal (%s)" % err, file=sys.stderr)
        shutil.rmtree(tmp, ignore_errors=True)
        return 0
    rows.sort(key=lambda x: -x[0])
    for cnt, sym in rows[:topn]:
        print("  %12d calls  %s" % (cnt, map_name(sym, names)))
    shutil.rmtree(tmp, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
