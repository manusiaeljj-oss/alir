#!/usr/bin/env python3
"""Metrik compiler v3 (definisi ADR 0004) + waktu build/self-host."""
import argparse
import glob
import os
import statistics
import subprocess
import sys
import tempfile
import time


def strip_comments_count(path):
    s = open(path, encoding="utf-8").read()
    out = []
    i = 0
    n = len(s)
    line_has = False
    in_str = False
    in_blk = False
    while i < n:
        c = s[i]
        nxt = s[i + 1] if i + 1 < n else ""
        if c == "\n":
            if line_has:
                out.append(1)
            out.append(0)
            line_has = False
            i += 1
            continue
        if in_blk:
            if c == "*" and nxt == "/":
                in_blk = False
                i += 2
            else:
                i += 1
            continue
        if in_str:
            if c == "\\" and i + 1 < n:
                i += 2
            elif c == '"':
                in_str = False
                i += 1
            else:
                i += 1
            continue
        if c == '"':
            in_str = True
            line_has = True
            i += 1
            continue
        if c == "/" and nxt == "/":
            while i < n and s[i] != "\n":
                i += 1
            continue
        if c == "/" and nxt == "*":
            in_blk = True
            i += 2
            continue
        if c == "#" and not line_has:
            while i < n and s[i] != "\n":
                i += 1
            continue
        if not c.isspace():
            line_has = True
        i += 1
    if line_has:
        out.append(1)
    return sum(out)


def loc_efektif(v3):
    files = [os.path.join(v3, "compiler.alir")]
    for f in sorted(glob.glob(os.path.join(v3, "src", "*.flow"))):
        if os.path.basename(f) == "rt_text.flow":
            continue
        files.append(f)
    total = 0
    detail = []
    for f in files:
        n = strip_comments_count(f)
        rel = os.path.relpath(f, os.path.dirname(v3))
        detail.append((rel, n))
        total += n
    return total, detail


def run_median(cmd, cwd, runs=3):
    vals = []
    for _ in range(runs):
        t0 = time.perf_counter()
        subprocess.run(cmd, cwd=cwd, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, check=True)
        vals.append((time.perf_counter() - t0) * 1000.0)
    return statistics.median(vals)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=None)
    ap.add_argument("--detail", action="store_true")
    ap.add_argument("--no-timing", action="store_true")
    args = ap.parse_args()
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(args.root) if args.root else os.path.abspath(os.path.join(here, "..", ".."))
    v3 = os.path.join(root, "v3")
    cc = os.environ.get("CC", "cc")
    loc, detail = loc_efektif(v3)
    cbytes = os.path.getsize(os.path.join(v3, "compiler.c"))
    base = tempfile.mkdtemp(prefix="alir-metrics-")
    try:
        stage1 = os.path.join(base, "stage1")
        subprocess.run([cc, "-std=c11", "-O2", "-w", os.path.join(v3, "compiler.c"), "-o", stage1], check=True)
        subprocess.run(["strip", stage1], check=True)
        s1bytes = os.path.getsize(stage1)
        seed_ms = host_ms = 0.0
        if not args.no_timing:
            seed = os.path.join(base, "seed")
            subprocess.run([cc, "-std=c11", "-O2", "-w", os.path.join(root, "selfhost", "compiler.c"), "-o", seed], check=True)
            seed_ms = run_median([seed, "--fast", "compiler.alir"], v3, 3)
            host_ms = run_median([stage1, "--kompat-v02", "--emit-c", "compiler.alir"], v3, 3)
    finally:
        import shutil
        shutil.rmtree(base, ignore_errors=True)
    print("loc_efektif=%d" % loc)
    print("compiler_c_bytes=%d" % cbytes)
    print("stage1_stripped_bytes=%d" % s1bytes)
    print("seed_bootstrap_ms=%.1f" % seed_ms)
    print("selfhost_ms=%.1f" % host_ms)
    if args.detail:
        for rel, n in detail:
            print("loc_file %s=%d" % (rel, n))


if __name__ == "__main__":
    main()
