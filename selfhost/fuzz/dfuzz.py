#!/usr/bin/env python3
"""Differential fuzzer for Alir's bounds-check elision.

Random programs are compiled by three compilers and must behave identically:

  oracle  stage0.c with every elision proof disabled (always checks)
  new     the self-hosted compiler built from selfhost/compiler.c
  stage0  stage0.c as shipped (has its own interval analysis)

A program is compared by exit status, stdout and the first stderr line. Any
difference between oracle and new/stage0 is an unsound elision (or a codegen
bug) and the program is saved to the failures directory.

Programs that time out in the oracle are skipped. "No difference" means
nothing was found, not that nothing exists: this is a bug finder, not a proof.

Usage: dfuzz.py [--count N] [--seed S] [--budget SECONDS] [--jobs J]
                [--old PATH_TO_COMPILER_BINARY] [--out DIR]
Exit status: 0 = no difference, 1 = difference found, 2 = setup failure.
"""
import argparse
import os
import random
import subprocess
import sys
import tempfile
import time
from multiprocessing import Pool

HERE = os.path.dirname(os.path.abspath(__file__))
SELFHOST = os.path.dirname(HERE)
CC = os.environ.get("CC", "gcc")
COMPILE_TIMEOUT = 20
RUN_TIMEOUT = 0.4
WORK = None
BIN = {}


def gen(rnd):
    """Generate one random Alir program."""
    sizes = [rnd.choice([3, 5, 10]) for _ in range(2)]
    nv = 4
    lines = [f"state a{j}: int[{s}];" for j, s in enumerate(sizes)]
    for k in range(nv):
        init = rnd.choice([0, 0, 1, 2, 3, rnd.randint(0, 14), 20])
        lines.append(f"state v{k}: int = {init};")
    lines.append("fungsi g0() -> int {\n    v0 = %d;\n    v1 = %d;\n    kembali 0;\n}"
                 % (rnd.choice([0, 1, 20]), rnd.choice([0, 2, 15])))

    def var():
        return f"v{rnd.randrange(nv)}"

    def const():
        return str(rnd.choice([0, 1, 2, 3, 4, 5, 9, 10, 11, 20]))

    def expr():
        r = rnd.random()
        if r < .25: return const()
        if r < .55: return var()
        if r < .70: return f"{var()} + {const()}"
        if r < .80: return f"{var()} - {const()}"
        if r < .87: return f"{var()} * {const()}"
        if r < .93: return f"{var()} % {rnd.choice(['2', '3', '4', '7'])}"
        return f"{var()} / {rnd.choice(['2', '3'])}"

    def cond():
        op = rnd.choice(["<", "<=", ">", ">=", "==", "!="])
        return f"{var()} {op} {rnd.choice([const(), var()])}"

    def stmt(depth, ind):
        p = "    " * ind
        r = rnd.random()
        if r < .22: return f"{p}{var()} = {expr()};"
        if r < .42: return f"{p}a{rnd.randrange(2)}[{expr()}] = {expr()};"
        if r < .55: return f"{p}cetak(a{rnd.randrange(2)}[{expr()}]);"
        if r < .62: return f"{p}cetak({var()});"
        if r < .66: return f"{p}g0();"
        if depth >= 3: return f"{p}{var()} = {expr()};"
        if depth <= 1 and rnd.random() < .30:   # shapes that broke v0.2.4
            v, j = var(), rnd.randrange(2)
            if rnd.random() < .6:
                return (f"{p}jika ({cond()}) {{\n{p}    {v} = {const()};\n{p}}} selain "
                        f"{{\n{p}    a{j}[{v}] = {const()};\n{p}}}")
            return (f"{p}selama (a{j}[{v}] == 0) {{\n{p}    a{j}[{rnd.randrange(3)}] = 1;"
                    f"\n{p}    {v} = {const()};\n{p}}}")
        if r < .82:
            body = "\n".join(stmt(depth + 1, ind + 1) for _ in range(rnd.randint(1, 3)))
            s = f"{p}jika ({cond()}) {{\n{body}\n{p}}}"
            if rnd.random() < .7:
                other = "\n".join(stmt(depth + 1, ind + 1) for _ in range(rnd.randint(1, 3)))
                s += f" selain {{\n{other}\n{p}}}"
            return s
        v = var()
        bound = rnd.choice([const(), const(), var()])
        shape = rnd.random()
        if shape < .6: head, step = f"{v} < {bound}", f"{v} = {v} + 1;"
        elif shape < .75: head, step = f"{v} <= {bound}", f"{v} = {v} + 1;"
        elif shape < .9: head, step = f"{v} > {bound}", f"{v} = {v} - 1;"
        else: head, step = f"{v} >= {bound}", f"{v} = {v} - 1;"
        body = [stmt(depth + 1, ind + 1) for _ in range(rnd.randint(1, 3))]
        pos = rnd.choice([len(body)] * 3 + [0, rnd.randint(0, len(body))])
        if rnd.random() < .1: step = f"{v} = {v} + 2;"
        body.insert(pos, "    " * (ind + 1) + step)
        if rnd.random() < .12: head = f"a{rnd.randrange(2)}[{expr()}] == 0"
        return f"{p}selama ({head}) {{\n" + "\n".join(body) + f"\n{p}}}"

    lines += [stmt(0, 0) for _ in range(rnd.randint(2, 6))]
    lines.append("cetak(a0[0]);")
    return "\n".join(lines) + "\n"


def sh(cmd, timeout=COMPILE_TIMEOUT, **kw):
    return subprocess.run(cmd, capture_output=True, timeout=timeout, **kw)


def setup(work, old_binary):
    """Build oracle, new compiler and stage0 into WORK; returns {name: path}."""
    src = open(os.path.join(SELFHOST, "stage0.c")).read()
    for sig in ("static int loop_index_safe(", "static int static_index_in_bounds("):
        i = src.index(sig)
        j = src.index("{", src.index(")", i))
        src = src[:j + 1] + "\n    return 0;\n" + src[j + 1:]
    if "fast_mode = 1" not in src:
        raise SystemExit("dfuzz: stage0.c layout changed (fast_mode); update dfuzz.py")
    src = src.replace("fast_mode = 1", "fast_mode = 0")
    open(os.path.join(work, "oracle.c"), "w").write(src)
    jobs = [("oracle", os.path.join(work, "oracle.c")),
            ("stage0", os.path.join(SELFHOST, "stage0.c")),
            ("new", os.path.join(SELFHOST, "compiler.c"))]
    paths = {}
    for name, c_file in jobs:
        exe = os.path.join(work, name)
        r = sh([CC, "-std=c11", "-O2", "-w", c_file, "-o", exe])
        if r.returncode != 0:
            raise SystemExit(f"dfuzz: cannot build {name}: {r.stderr.decode()[:300]}")
        paths[name] = exe
    if old_binary:
        paths["old"] = old_binary
    return paths


def build_and_run(name, flow, d):
    """Compile flow with compiler `name`, run it; return a comparable tuple."""
    c_file = os.path.join(d, name + ".c")
    if name in ("oracle", "stage0"):
        r = sh([BIN[name], flow, c_file])
    else:
        r = sh([BIN[name], flow])
        open(c_file, "wb").write(r.stdout)
    if r.returncode != 0:
        return ("REJECT", r.stderr.decode("latin1")[:60])
    exe = os.path.join(d, name + ".out")
    g = sh([CC, "-std=c11", "-O0", "-w", c_file, "-o", exe])
    if g.returncode != 0:
        return ("CCFAIL", g.stderr.decode("latin1")[:80])
    try:
        x = subprocess.run([exe], capture_output=True, timeout=RUN_TIMEOUT,
                           stdin=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        return ("TIMEOUT",)
    err = x.stderr.decode("latin1").splitlines()
    return ("RUN", x.returncode, x.stdout.decode("latin1")[:200], err[0] if err else "")


def one(seed):
    src = gen(random.Random(seed))
    d = os.path.join(WORK, f"w{os.getpid()}")
    os.makedirs(d, exist_ok=True)
    flow = os.path.join(d, "p.flow")
    open(flow, "w").write(src)
    res = {n: build_and_run(n, flow, d) for n in BIN}
    return seed, src, res


def init_worker(work, bins):
    global WORK, BIN
    WORK, BIN = work, bins


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=300)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--budget", type=float, default=240.0)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    ap.add_argument("--old", help="optional older compiler binary; its differences are reported but do not fail the run")
    ap.add_argument("--out", default="fuzz-failures")
    args = ap.parse_args()

    with tempfile.TemporaryDirectory() as work:
        bins = setup(work, args.old)
        t0 = time.time()
        stats = {"programs": 0, "skipped_timeout": 0, "compared": 0}
        diffs = {k: [] for k in bins if k != "oracle"}
        with Pool(args.jobs, init_worker, (work, bins)) as pool:
            for seed, src, res in pool.imap_unordered(one, range(args.seed, args.seed + args.count), chunksize=4):
                stats["programs"] += 1
                ref = res["oracle"]
                if ref[0] != "RUN" or any(r[0] == "TIMEOUT" for r in res.values()):
                    stats["skipped_timeout"] += 1
                    continue
                stats["compared"] += 1
                for name in diffs:
                    if res[name] != ref:
                        diffs[name].append((seed, src, ref, res[name]))
                if time.time() - t0 > args.budget:
                    break
        print(f"dfuzz: {stats} in {time.time() - t0:.0f}s (seeds {args.seed}..)")
        failing = False
        for name, lst in diffs.items():
            print(f"dfuzz: {name}: {len(lst)} difference(s)")
            if lst and name != "old":
                failing = True
                os.makedirs(args.out, exist_ok=True)
                for seed, src, ref, got in lst[:10]:
                    path = os.path.join(args.out, f"{name}-seed{seed}.flow")
                    open(path, "w").write(src)
                    print(f"  saved {path}\n    oracle: {ref}\n    {name}: {got}")
        sys.exit(1 if failing else 0)


if __name__ == "__main__":
    main()
