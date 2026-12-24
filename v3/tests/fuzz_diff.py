#!/usr/bin/env python3
"""Fuzzing diferensial deterministik: interpreter vs backend C (opt & no-opt).

Menghasilkan program Alir v3 bertipe benar secara acak (aritmetika checked/
wrapping, array, cabang &&/||, loop naik/turun, fungsi) lalu membandingkan
stdout, stderr, dan kode keluar ketiga jalur. Dipakai oleh harness/CI.
"""
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

ALIR = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "build", "alir-v3")
N = int(sys.argv[2]) if len(sys.argv) > 2 else 8
SEED = int(sys.argv[3]) if len(sys.argv) > 3 else 1
CC = os.environ.get("CC", "cc")

rng = random.Random(SEED)
CONSTS = [0, 1, 2, 3, 4, 5, 7, 10, 17, 100, 255, 256, 1000, -1, -2, -5, 9223372036854775807]


def gen_int(depth=0, vars_=("a", "b", "c", "x")):
    if depth > 2 or rng.random() < 0.35:
        if rng.random() < 0.3:
            return str(rng.choice(CONSTS))
        return rng.choice(vars_)
    op = rng.choice(["+", "-", "*", "/", "%", "+%", "-%", "*%"])
    if rng.random() < 0.35:
        op = rng.choice(["&", "|", "^"])
        return "(" + gen_int(depth + 1, vars_) + " " + op + " " + gen_int(depth + 1, vars_) + ")"
    if rng.random() < 0.25:
        op = rng.choice(["<<", ">>", ">>>"])
        cnt = rng.choice(["0", "1", "31", "32", "62", "63", "64", "-1"])
        return "(" + gen_int(depth + 1, vars_) + " " + op + " " + cnt + ")"
    if rng.random() < 0.12:
        return "(~" + gen_int(depth + 1, vars_) + ")"
    return "(" + gen_int(depth + 1, vars_) + " " + op + " " + gen_int(depth + 1, vars_) + ")"


def gen_cond(depth=0, vars_=("a", "b", "c", "x")):
    if depth > 1 or rng.random() < 0.5:
        v = rng.choice(list(vars_))
        op = rng.choice(["<", "<=", ">", ">=", "==", "!="])
        return "(" + v + " " + op + " " + str(rng.choice([0, 1, 2, 3, 5, 7, -1, 10])) + ")"
    return "(" + gen_cond(depth + 1, vars_) + " " + rng.choice(["&&", "||"]) + " " + gen_cond(depth + 1, vars_) + ")"


def make_program():
    lines = [
        "state a: int = %d;" % rng.choice([0, 1, 2, 3, 5, -2, -7, 10]),
        "state b: int = %d;" % rng.choice([0, 1, 2, 3, 4, -1, 5]),
        "state c: int = %d;" % rng.choice([0, 1, 2, 3, -3]),
        "state arr: int[8] = {10, 20, 30, 40, 50, 60, 70, 80};",
        "struktur KecilF { p: int; q: int; }",
        "struktur WadahF { k: KecilF; xs: int[3]; t: teks; }",
        "state gkF: KecilF = {1, 2};",
        "state gwF: WadahF = {{3, 4}, {5, 6, 7}, \"zz\"};",
        "state gtF: teks = \"\";",
        "fungsi buatW(n: int) -> WadahF {",
        "    state w: WadahF = {{n, n + 1}, {n + 2, n + 3, n + 4}, \"ab\"};",
        "    kembali w;",
        "}",
        "fungsi ubahW(w: WadahF) -> int {",
        "    w.k.p = w.k.p + 1;",
        "    w.xs[1] = w.xs[1] + 2;",
        "    kembali w.k.p + w.xs[1] + panjang(w.t);",
        "}",
        "fungsi totalK(s: KecilF[]) -> int {",
        "    state i: int = 0;",
        "    state t: int = 0;",
        "    selama (i < panjang(s)) { t = t + s[i].p + s[i].q; i = i + 1; }",
        "    kembali t;",
        "}",
        "fungsi tf(n: int) -> teks {",
        "    state t: teks = teks_gabung(\"t\", teks_salin(\"x\"));",
        "    jika (n % 2 == 0) { kembali teks_gabung(t, \"e\"); }",
        "    kembali t;",
        "}",
        "fungsi tg(a: teks, b: teks) -> teks {",
        "    kembali teks_gabung(teks_gabung(a, \"+\"), b);",
        "}",
        "fungsi logF(s: teks) -> int {",
        "    gtF = teks_gabung(gtF, s);",
        "    kembali panjang(gtF);",
        "}",
        "fungsi panggilF(n: int) -> int {",
        "    state a: teks = tf(n);",
        "    state b: teks = tf(n + 1);",
        "    state c: teks = tg(a, b);",
        "    state d: teks = tf(n + 2);",
        "    kembali panjang(a) + panjang(b) + panjang(c) + panjang(d);",
        "}",
        "state w1: WadahF = buatW(a);",
        "state w2: WadahF = w1;",
        "w2.k.q = w2.k.q + 5;",
        "w2.xs[0] = w2.xs[0] + 7;",
        "cetak(w1.k.q + w1.xs[0] + w1.xs[2] + panjang(w1.t));",
        "cetak(w2.k.q + w2.xs[0] + w2.xs[2] + panjang(w2.t));",
        "cetak(ubahW(w1));",
        "cetak(gwF.k.p + gwF.xs[1] + panjang(gwF.t));",
        "state ksF: KecilF[3] = {{a, b}, {a + 1, b + 1}, {a + 2, b + 2}};",
        "cetak(totalK(ksF));",
        "ksF[1].p = ksF[1].p + 9;",
        "cetak(ksF[1].p + ksF[1].q);",
        "state mF: int[2][3];",
        "mF[2][1] = a;",
        "cetak(mF[2][1]);",
        "fungsi f(i: int, x: int) -> int {",
        "    state r: int = x;",
        "    jika (i >= 0 && i < 8) {",
        "        r = r + arr[i];",
        "    } selain jika (i >= 2 && i <= 5) {",
        "        r = r - arr[i];",
        "    }",
    ]
    if rng.random() < 0.5:
        lines += ["    state k: int = 0;", "    selama (k < 8) {", "        r = r + arr[k] % 17;", "        k = k + 1;", "    }"]
    else:
        lines += ["    state k: int = 7;", "    selama (k >= 0) {", "        r = r + arr[k] % 13;", "        k = k - 1;", "    }"]
    lines += ["    kembali r;", "}", "fungsi g(x: int) -> int {", "    state y: int = x;"]
    if rng.random() < 0.7:
        addop = rng.choice(["+", "-", "*", "+%", "-%", "*%"])
        lines.append("    jika (" + gen_cond() + ") { y = y " + addop + " " + gen_int(1, ("x", "a", "b", "c")) + "; }")
        if rng.random() < 0.5:
            lines.append("    selain { y = y " + rng.choice(["+", "-"]) + " 3; }")
    else:
        addop = rng.choice(["+", "-", "*", "+%", "-%", "*%"])
        lines.append("    y = y " + addop + " " + gen_int(1, ("x", "a", "b", "c")) + ";")
    lines += ["    kembali y;", "}", "cetak(f(a, b));", "cetak(g(c));",
              "cetak(panggilF(a));",
              "cetak(panjang(tg(tf(a), tf(b))));",
              "cetak(logF(tf(c)));",
              "cetak(logF(tg(tf(a), tf(b))));",
              "cetak(panjang(gtF));"]
    if rng.random() < 0.6:
        lines.append("cetak(" + gen_int(2, ("a", "b", "c")) + ");")
    fvals = ["0.0", "-0.0", "1.0", "-1.0", "0.5", "2.5", "0.1", "3.75", "1024.25", "-0.125"]
    fv = [rng.choice(fvals) for _ in range(4)]
    lines += [
        "state fa: float = %s;" % fv[0],
        "state fb: float = %s;" % fv[1],
        "state fc: float = %s;" % fv[2],
        "state fd: float = %s;" % fv[3],
        "cetak(float_bit(fa + fb));",
        "cetak(float_bit(fa - fc));",
        "cetak(float_bit(fb * fd));",
        "cetak(float_bit(fa / fb));",
    ]
    if rng.random() < 0.5:
        lines.append("cetak(float_bit(ke_float(%s)));" % rng.choice(["0", "1", "-1", "42", "9007199254740993"]))
        lines.append("cetak(ke_int(fc));")
        lines.append("jika (fd < fc) { cetak(1); } selain { cetak(0); }")
    if rng.random() < 0.5:
        lines.append("state fneg: float = -fa;")
        lines.append("cetak(float_bit(fneg));")
        lines.append("cetak(ke_int(fneg));")
    return "\n".join(lines) + "\n"


def run(cmd, timeout=15, env=None):
    try:
        p = subprocess.run(cmd, stdin=subprocess.DEVNULL, capture_output=True,
                           timeout=timeout, env=env)
        return p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired:
        return "timeout", b"", b""


def run_bin(binp, src, env=None):
    return run(["bash", "-c", 'exec -a "$1" "$2"', "_", str(src), str(binp)], env=env)


def main():
    base = os.environ.get("TMPDIR") or None
    work = Path(tempfile.mkdtemp(prefix="alir-fuzz-", dir=base if base and os.path.isdir(base) else None))
    fails = 0
    try:
        for k in range(N):
            src = work / "fuzz.alir"
            prog = make_program()
            if rng.random() < 0.5:
                (work / "libf.alir").write_text(
                    "publik fungsi tambah(x: int) -> int { kembali x + 11; }\n")
                prog = 'impor "libf.alir" sebagai L;\n' + prog + "cetak(L.tambah(a));\n"
            src.write_text(prog)
            ri = run([ALIR, str(src)])
            if ri[0] == "timeout":
                print("FUZZ TIMEOUT interp case", k, file=sys.stderr)
                fails += 1
                continue
            outputs = {"interp": ri}
            poison_env = os.environ.copy()
            poison_env["ALIR_POISON_REWIND"] = "1"
            for label, extra, env in (("norewind", ["--no-frame-rewind"], None),
                                      ("poison", ["--poison-rewind"], poison_env)):
                rc = run([ALIR] + extra + ["--emit-c", str(src)])
                if rc[0] != 0:
                    print("FUZZ EMIT FAIL", label, k, rc[2][:300], file=sys.stderr)
                    fails += 1
                    outputs = None
                    break
                cpath = work / ("%s.c" % label)
                cpath.write_bytes(rc[1])
                binp = work / ("%s.bin" % label)
                g = subprocess.run([CC, "-std=c11", "-O0", "-w", str(cpath), "-o", str(binp)], capture_output=True)
                if g.returncode != 0:
                    print("FUZZ GCC FAIL", label, k, g.stderr[:300], file=sys.stderr)
                    fails += 1
                    outputs = None
                    break
                outputs[label] = run_bin(binp, src, env)
            if outputs is None:
                continue
            if outputs["interp"] != outputs["norewind"] or outputs["interp"] != outputs["poison"]:
                art = os.environ.get("ALIR_FUZZ_ARTIFACT_DIR")
                if art:
                    os.makedirs(art, exist_ok=True)
                    open(os.path.join(art, "seed.txt"), "w").write("%d\n" % SEED)
                    open(os.path.join(art, "case_%d.alir" % k), "w").write(src.read_text())
                    if (work / "libf.alir").exists():
                        open(os.path.join(art, "case_%d_libf.alir" % k), "w").write((work / "libf.alir").read_text())
                print("FUZZ MISMATCH case", k, "seed", SEED, file=sys.stderr)
                print(src.read_text(), file=sys.stderr)
                for name, out in outputs.items():
                    print(" ", name, out[0], out[1][:200], out[2][:200], file=sys.stderr)
                fails += 1
                if fails >= 3:
                    break
    finally:
        import shutil
        shutil.rmtree(work, ignore_errors=True)
    print("fuzz differential: %d kasus, %d gagal (seed %d)" % (N, fails, SEED))
    if fails:
        print("reproduksi: python3 v3/tests/fuzz_diff.py ./v3/build/alir-v3 %d %d" % (N, SEED), file=sys.stderr)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
