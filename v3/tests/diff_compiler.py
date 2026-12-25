#!/usr/bin/env python3
"""Differential kompiler: stage-1 (dari seed) vs kanonik (v3/compiler.c).

Menjalankan korpus program, diagnostik negatif, korpus masukan buruk statis
(v3/tests/robust), dan (bila diminta) mutasi deterministik pada kedua biner.
Perbedaan kode keluar, stdout, atau stderr setelah normalisasi path = gagal.
"""
import argparse
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
V3 = HERE.parent
ROOT = V3.parent
ROBUST = HERE / "robust"


def norm(data, replacements):
    out = data
    for old, new in replacements:
        if old:
            out = out.replace(old.encode(), new.encode())
    # Normalisasi path absolut yang tersisa bila format sama-sama menunjuk
    # direktori kerja sementara.
    out = re.sub(rb"/tmp/[A-Za-z0-9_.-]+", b"<TMP>", out)
    return out


def run_case(binp, args, timeout, env=None):
    try:
        p = subprocess.run([str(binp)] + args, stdin=subprocess.DEVNULL,
                           capture_output=True, timeout=timeout, env=env)
        return p.returncode, p.stdout, p.stderr, False
    except subprocess.TimeoutExpired:
        return None, b"", b"", True


def get_robust_cases():
    cases = []
    manifest = ROBUST / "cases.tsv"
    if not manifest.is_file():
        return cases
    for line in manifest.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) < 4:
            continue
        extra = parts[4].strip() if len(parts) > 4 else ""
        cases.append((parts[0], extra))
    return cases


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("stage1")
    ap.add_argument("canonical")
    ap.add_argument("--mutations", type=int, default=0)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--timeout", type=int, default=60)
    args = ap.parse_args()
    stage1 = Path(args.stage1).resolve()
    canonical = Path(args.canonical).resolve()
    for b in (stage1, canonical):
        if not b.is_file() or not os.access(b, os.X_OK):
            print("diff compiler: biner tidak executable: %s" % b, file=sys.stderr)
            return 1

    base = os.environ.get("TMPDIR") or None
    work = Path(tempfile.mkdtemp(prefix="alir-diffcomp-",
                                 dir=base if base and os.path.isdir(base) else None))
    jobs = []
    for p in sorted((HERE / "programs").glob("*.alir")):
        jobs.append(("program", str(p), ["--typecheck"]))
    for p in sorted((HERE / "frontend" / "neg").glob("*.alir")):
        jobs.append(("neg", str(p), ["--typecheck"]))
    for name, extra in get_robust_cases():
        p = ROBUST / name
        if p.is_file():
            if extra:
                jobs.append(("robust-kompat", str(p), extra.split() + ["--run"]))
            else:
                for mode in ("--run", "--emit-c", "--typecheck"):
                    jobs.append(("robust", str(p), [mode]))

    rng = random.Random(args.seed)
    if args.mutations > 0:
        corpus = sorted((HERE / "programs").glob("*.alir")) + \
                 sorted((HERE / "frontend").rglob("*.alir")) + \
                 sorted(ROBUST.glob("*.in"))
        corpus = [p for p in corpus if p.is_file()]
        if corpus:
            junk = b"{}()[];:,\"'\\@#$%^&*0123456789abcdef \n\t"
            for k in range(args.mutations):
                sample = corpus[rng.randrange(len(corpus))]
                data = bytearray(sample.read_bytes())
                mode = rng.randrange(5)
                if mode == 0 and data:
                    data = data[:rng.randrange(len(data) + 1)]
                elif mode == 1 and data:
                    for _ in range(rng.randrange(1, 5)):
                        data[rng.randrange(len(data))] = junk[rng.randrange(len(junk))]
                elif mode == 2 and data:
                    pos = rng.randrange(len(data) + 1)
                    data[pos:pos] = bytes(junk[rng.randrange(len(junk))]
                                          for _ in range(rng.randrange(1, 8)))
                elif mode == 3 and data:
                    a = rng.randrange(len(data))
                    b = min(len(data), a + rng.randrange(1, 16))
                    del data[a:b]
                else:
                    data = bytearray(bytes(junk[rng.randrange(len(junk))]
                                           for _ in range(rng.randrange(0, 64))))
                target = work / ("mut_%d.in" % k)
                target.write_bytes(data)
                flag = "--emit-c" if rng.random() < 0.25 else "--typecheck"
                jobs.append(("mutasi", str(target), [flag]))

    reps = [(str(work), "<WORK>"), (str(ROOT), "<ROOT>"), (str(V3), "<V3>")]
    fails = 0
    checked = 0
    try:
        for kind, src, flags in jobs:
            r1 = run_case(stage1, flags + [src], args.timeout)
            r2 = run_case(canonical, flags + [src], args.timeout)
            checked += 1
            if r1[3] or r2[3]:
                print("diff compiler TIMEOUT %s %s %s" % (kind, flags, src), file=sys.stderr)
                fails += 1
            else:
                a = (r1[0], norm(r1[1], reps), norm(r1[2], reps))
                b = (r2[0], norm(r2[1], reps), norm(r2[2], reps))
                if a != b:
                    print("diff compiler BEDA %s %s %s: rc %s/%s" %
                          (kind, " ".join(flags), src, r1[0], r2[0]), file=sys.stderr)
                    if a[2] != b[2]:
                        print("  stderr stage1: %r" % a[2][:200], file=sys.stderr)
                        print("  stderr kanonik: %r" % b[2][:200], file=sys.stderr)
                    if a[1] != b[1]:
                        print("  stdout beda (%d vs %d byte)" %
                              (len(a[1]), len(b[1])), file=sys.stderr)
                    fails += 1
            if fails >= 5:
                break
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print("diff compiler: %d kasus, %d beda" % (checked, fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
