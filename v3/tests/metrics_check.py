#!/usr/bin/env python3
"""Cocokkan angka metrics di README dengan keluaran metrics.py."""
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

files = [os.path.join(root, "v3", "README.md")]
root_readme = os.path.join(root, "README.md")
if os.path.isfile(root_readme) and os.path.abspath(root_readme) != os.path.abspath(files[0]):
    files.append(root_readme)

bad = 0
for path in files:
    if not os.path.isfile(path):
        continue
    text = open(path, encoding="utf-8").read()
    rel = os.path.relpath(path, root)
    patterns = [
        ("LOC efektif compiler", r"LOC efektif compiler[^\n]*?\|\s*([0-9]+)\b", "loc_efektif", 0.0),
        ("v3/compiler.c", r"`v3/compiler\.c`[^\n]*?\|\s*([0-9]+)\s*B\b", "compiler_c_bytes", 0.0),
        ("Binary stage-1", r"Binary stage-1[^\n]*?\|\s*([0-9]+)\s*B\b", "stage1_stripped_bytes", 0.0),
        ("Bootstrap seed", r"Bootstrap seed[^\n]*?\|\s*([0-9]+)\s*ms\b", "seed_bootstrap_ms", 10.0),
        ("Self-host", r"Self-host kanonik[^\n]*?\|\s*([0-9]+)\s*ms\b", "selfhost_ms", 10.0),
    ]
    for label, pat, key, tol in patterns:
        mt = re.search(pat, text)
        if not mt:
            if rel == "v3/README.md":
                print("metrics-check: %s: label %s tidak ditemukan" % (rel, label), file=sys.stderr)
                bad += 1
            continue
        got = float(mt.group(1))
        exp = float(m[key])
        if tol == 0.0:
            ok = abs(got - exp) < 0.5
        else:
            ok = abs(got - exp) <= max(tol, abs(exp) * tol)
        if not ok:
            print("metrics-check: %s: %s=%g tidak cocok metrics=%.1f" % (rel, label, got, exp), file=sys.stderr)
            bad += 1
if bad:
    sys.exit(1)
print("metrics-check: OK (LOC %s, compiler.c %s B, stage1 %s B)" %
      (m["loc_efektif"], m["compiler_c_bytes"], m["stage1_stripped_bytes"]))
