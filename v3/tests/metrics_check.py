#!/usr/bin/env python3
"""Cek angka metrics deterministik dan batas platform ADR 0004.

Deterministik (harus sama persis): LOC efektif, ukuran compiler.c kanonik,
jumlah cek harness. Bergantung platform (ukuran binary stage-1, milidetik)
hanya diperiksa terhadap batas keras ADR 0004, bukan terhadap mesin asal.
"""
import argparse
import os
import re
import subprocess
import sys

ap = argparse.ArgumentParser()
ap.add_argument("--root", default=None)
args = ap.parse_args()
here = os.path.dirname(os.path.abspath(__file__))
root = os.path.abspath(args.root) if args.root else os.path.abspath(os.path.join(here, "..", ".."))
r = subprocess.run([sys.executable, os.path.join(here, "metrics.py"), "--root", root],
                   capture_output=True, text=True)
if r.returncode != 0:
    print(r.stderr, file=sys.stderr)
    sys.exit(1)
m = {}
for line in r.stdout.splitlines():
    if "=" in line:
        k, v = line.split("=", 1)
        m[k] = v

# Batas keras ADR 0004 revisi v3.2.
LIM_STAGE1 = 1024 * 1024
LIM_SEED_MS = 500.0
LIM_SELFHOST_MS = 2000.0

files = [os.path.join(root, "v3", "README.md")]
root_readme = os.path.join(root, "README.md")
if os.path.isfile(root_readme) and os.path.abspath(root_readme) != os.path.abspath(files[0]):
    files.append(root_readme)

expected_count_path = os.path.join(here, "expected-count")
expected_count = None
if os.path.isfile(expected_count_path):
    expected_count = open(expected_count_path, encoding="utf-8").read().strip()

bad = 0
for path in files:
    if not os.path.isfile(path):
        continue
    text = open(path, encoding="utf-8").read()
    rel = os.path.relpath(path, root)
    # Metrik deterministik: harus sama persis.
    exact = [
        ("LOC efektif compiler", r"LOC efektif compiler[^\n]*?\|\s*([0-9]+)\b", "loc_efektif"),
        ("v3/compiler.c", r"`v3/compiler\.c`[^\n]*?\|\s*([0-9]+)\s*B\b", "compiler_c_bytes"),
    ]
    for label, pat, key in exact:
        mt = re.search(pat, text)
        if not mt:
            if rel == "v3/README.md":
                print("metrics-check: %s: label %s tidak ditemukan" % (rel, label), file=sys.stderr)
                bad += 1
            continue
        got = float(mt.group(1))
        exp = float(m[key])
        if abs(got - exp) >= 0.5:
            print("metrics-check: %s: %s=%g tidak cocok metrics=%.1f" %
                  (rel, label, got, exp), file=sys.stderr)
            bad += 1
    # Metrik bergantung platform: cek terhadap batas keras ADR 0004.
    platform = [
        ("Binary stage-1", r"Binary stage-1[^\n]*?\|\s*([0-9]+)\s*B\b",
         "stage1_stripped_bytes", LIM_STAGE1, "B"),
        ("Bootstrap seed", r"Bootstrap seed[^\n]*?\|\s*([0-9]+)\s*ms\b",
         "seed_bootstrap_ms", LIM_SEED_MS, "ms"),
        ("Self-host", r"Self-host kanonik[^\n]*?\|\s*([0-9]+)\s*ms\b",
         "selfhost_ms", LIM_SELFHOST_MS, "ms"),
    ]
    for label, pat, key, limit, unit in platform:
        cur = float(m[key])
        if cur > limit:
            print("metrics-check: %s: %s aktual %.0f %s melewati batas keras %.0f %s" %
                  (rel, label, cur, unit, limit, unit), file=sys.stderr)
            bad += 1
        mt = re.search(pat, text)
        if mt:
            claimed = float(mt.group(1))
            if claimed > limit:
                print("metrics-check: %s: %s dokumen %g %s melewati batas keras %.0f %s" %
                      (rel, label, claimed, unit, limit, unit), file=sys.stderr)
                bad += 1
        elif rel == "v3/README.md":
            print("metrics-check: %s: label %s tidak ditemukan" % (rel, label), file=sys.stderr)
            bad += 1
    # Jumlah cek harness deterministik.
    if expected_count is not None:
        mt = re.search(r"harness\s+([0-9]+)\s+cek", text)
        if mt:
            if mt.group(1) != expected_count:
                print("metrics-check: %s: jumlah cek harness=%s != expected-count=%s" %
                      (rel, mt.group(1), expected_count), file=sys.stderr)
                bad += 1
        elif rel == "v3/README.md":
            print("metrics-check: %s: label jumlah cek harness tidak ditemukan" % rel,
                  file=sys.stderr)
            bad += 1
if bad:
    sys.exit(1)
print("metrics-check: OK (LOC %s, compiler.c %s B, stage1 %s B <= %d B)" %
      (m["loc_efektif"], m["compiler_c_bytes"], m["stage1_stripped_bytes"], LIM_STAGE1))
