#!/usr/bin/env python3
"""Cek kriteria Fase 3 v3.3: sbyte/sinfo datar terhadap N dan limit 1 MiB."""
import os
import re
import shutil
import subprocess
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
v3 = os.path.dirname(here)
bin_path = os.environ.get("ALIR_BIN", os.path.join(v3, "build", "alir-v3"))
cc = os.environ.get("CC", "cc")
STAT_RE = re.compile(r"alir-stats: obj=(\d+) cell=(\d+) sbyte=(\d+) sinfo=(\d+) "
                     r"rewind=(\d+) reclaimed_bytes=(\d+)")


def compile_run(src, limit_kb=None):
    tmp = tempfile.mkdtemp(prefix="alir-flat-")
    try:
        cfile = os.path.join(tmp, "p.c")
        exe = os.path.join(tmp, "p")
        with open(cfile, "wb") as f:
            r = subprocess.run([bin_path, "--mem-stats", "--emit-c", src],
                               stdout=f, stderr=subprocess.PIPE)
        if r.returncode != 0:
            raise RuntimeError("emit-c gagal: %s" % r.stderr.decode()[:200])
        subprocess.run([cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        cfile, "-o", exe], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        env = os.environ.copy()
        if limit_kb is not None:
            env["ALIR_MEM_LIMIT_BYTES"] = str(limit_kb * 1024)
        p = subprocess.run([exe], capture_output=True, env=env, timeout=60)
        if p.returncode != 0:
            raise RuntimeError("program gagal (rc=%d): %s" %
                               (p.returncode, p.stderr.decode()[:300]))
        m = STAT_RE.search(p.stderr.decode("utf-8", "replace"))
        if not m:
            raise RuntimeError("format --mem-stats tidak dikenal")
        vals = [int(x) for x in m.groups()]
        return {
            "stdout": p.stdout,
            "obj": vals[0], "cell": vals[1], "sbyte": vals[2],
            "sinfo": vals[3], "rewind": vals[4], "reclaimed": vals[5],
        }
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def check_file(name):
    tpl_path = os.path.join(here, name + ".alir")
    tpl = open(tpl_path, encoding="utf-8").read()
    marker = "state n: int = 100000;"
    if marker not in tpl:
        raise RuntimeError("%s tidak memuat penanda N" % name)
    results = []
    tmp = tempfile.mkdtemp(prefix="alir-flat-src-")
    try:
        for n in (1000, 100000):
            src = os.path.join(tmp, "%s_%d.alir" % (name, n))
            open(src, "w", encoding="utf-8").write(
                tpl.replace(marker, "state n: int = %d;" % n))
            results.append((n, compile_run(src)))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    bad = False
    for field in ("sbyte", "sinfo"):
        a = results[0][1][field]
        b = results[1][1][field]
        base = max(a, b, 1)
        diff = abs(a - b) / base
        print("flat %-20s %-6s N=1000 %8d  N=100000 %8d  diff %.2f%%" %
              (name, field, a, b, diff * 100.0))
        if diff >= 0.10:
            bad = True
    if results[0][1]["rewind"] == 0 or results[0][1]["reclaimed"] == 0:
        print("flat %s: rewind/reclaimed nol" % name, file=sys.stderr)
        bad = True
    # Limit 1 MiB pada N=100000: kapasitas arena harus sudah stabil.
    tmp = tempfile.mkdtemp(prefix="alir-flat-limit-")
    try:
        src = os.path.join(tmp, "limit.alir")
        open(src, "w", encoding="utf-8").write(
            tpl.replace(marker, "state n: int = 100000;"))
        limited = compile_run(src, 1024)
        if limited["stdout"] != results[1][1]["stdout"]:
            print("flat %s: output dengan limit 1 MiB berbeda" % name,
                  file=sys.stderr)
            bad = True
        print("limit %-19s N=100000 ALIR_MEM_LIMIT_BYTES=1048576 OK" % name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return not bad


def main():
    ok = True
    for name in ("loop_fungsi_teks", "loop_fungsi_bersarang"):
        ok = check_file(name) and ok
    print("flat_check: %s" % ("OK" if ok else "GAGAL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
