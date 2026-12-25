#!/usr/bin/env python3
"""Fuzzing mutasi input compiler: tidak boleh crash/hang; error harus rapi.

Input diambil dari korpus tests/ dan dimutasi (potong, ganti byte, sisip byte,
acak). Kode keluar yang diterima: 0 (sukses), 1 (galat compile), 2 (I/O/CLI).
Crash (sinyal / kode 3 / kode lain) dianggap kegagalan.
"""
import os
import random
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ALIR = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "build", "alir-v3")
N = int(sys.argv[2]) if len(sys.argv) > 2 else 30
SEED = int(sys.argv[3]) if len(sys.argv) > 3 else 1
CANON = os.environ.get("ALIR_CANONICAL") or ""
HERE = Path(__file__).resolve().parent
V3 = HERE.parent

rng = random.Random(SEED)
corpus = sorted((V3 / "tests").rglob("*.alir")) + sorted((V3 / "tests").rglob("*.flow"))
corpus = [p for p in corpus if p.is_file()]
if not corpus:
    print("fuzz compiler: korpus kosong", file=sys.stderr)
    sys.exit(1)

base = os.environ.get("TMPDIR") or None
work = Path(tempfile.mkdtemp(prefix="alir-mut-", dir=base if base and os.path.isdir(base) else None))
fails = 0
junk = b"{}()[];:,\"'\\@#$%^&*0123456789abcdef \n\t"
valid_rc = {0, 1, 2}
try:
    for k in range(N):
        sample = corpus[rng.randrange(len(corpus))]
        data = bytearray(sample.read_bytes())
        mode = rng.randrange(5)
        if mode == 0 and data:
            data = data[: rng.randrange(len(data) + 1)]
        elif mode == 1 and data:
            for _ in range(rng.randrange(1, 5)):
                data[rng.randrange(len(data))] = junk[rng.randrange(len(junk))]
        elif mode == 2 and data:
            pos = rng.randrange(len(data) + 1)
            data[pos:pos] = bytes(junk[rng.randrange(len(junk))] for _ in range(rng.randrange(1, 8)))
        elif mode == 3 and data:
            a = rng.randrange(len(data))
            b = min(len(data), a + rng.randrange(1, 16))
            del data[a:b]
        else:
            data = bytearray(bytes(junk[rng.randrange(len(junk))] for _ in range(rng.randrange(0, 64))))
        target = work / "mut.alir"
        target.write_bytes(data)
        cmd = [ALIR, "--typecheck", str(target)]
        if rng.random() < 0.25:
            cmd = [ALIR, "--emit-c", str(target)]
        try:
            p = subprocess.run(cmd, stdin=subprocess.DEVNULL, capture_output=True, timeout=10,
                               env={**os.environ, "ALIR_LIMIT_KEDALAMAN_AST": "128"})
        except subprocess.TimeoutExpired:
            print("FUZZ COMPILER TIMEOUT case", k, "from", sample, file=sys.stderr)
            art = os.environ.get("ALIR_FUZZ_ARTIFACT_DIR")
            if art:
                os.makedirs(art, exist_ok=True)
                open(os.path.join(art, "seed.txt"), "w").write("%d\n" % SEED)
                open(os.path.join(art, "case_%d.alir" % k), "wb").write(data)
            fails += 1
            continue
        if CANON:
            try:
                pc = subprocess.run([CANON] + cmd[1:], stdin=subprocess.DEVNULL,
                                    capture_output=True, timeout=10,
                                    env={**os.environ, "ALIR_LIMIT_KEDALAMAN_AST": "128"})
            except subprocess.TimeoutExpired:
                print("FUZZ COMPILER CANON TIMEOUT case", k, "from", sample, file=sys.stderr)
                fails += 1
                continue
            n1 = p.stderr.replace(str(work).encode(), b"<WORK>")
            n2 = pc.stderr.replace(str(work).encode(), b"<WORK>")
            if p.returncode != pc.returncode or n1 != n2:
                art = os.environ.get("ALIR_FUZZ_ARTIFACT_DIR")
                if art:
                    os.makedirs(art, exist_ok=True)
                    open(os.path.join(art, "seed.txt"), "w").write("%d\n" % SEED)
                    open(os.path.join(art, "case_%d.alir" % k), "wb").write(data)
                print("FUZZ COMPILER DIFF case", k, "rc", p.returncode, pc.returncode,
                      "from", sample, file=sys.stderr)
                print(n1[:300], file=sys.stderr)
                print(n2[:300], file=sys.stderr)
                fails += 1
                if fails >= 3:
                    break
        if p.returncode not in valid_rc:
            art = os.environ.get("ALIR_FUZZ_ARTIFACT_DIR")
            if art:
                os.makedirs(art, exist_ok=True)
                open(os.path.join(art, "seed.txt"), "w").write("%d\n" % SEED)
                open(os.path.join(art, "case_%d.alir" % k), "wb").write(data)
            print("FUZZ COMPILER CRASH case", k, "rc", p.returncode, "from", sample, file=sys.stderr)
            print(data[:400], file=sys.stderr)
            print(p.stderr[:400], file=sys.stderr)
            fails += 1
            if fails >= 3:
                break
        if p.returncode == 1 and b"error[" not in p.stderr and b"alir:" not in p.stderr:
            art = os.environ.get("ALIR_FUZZ_ARTIFACT_DIR")
            if art:
                os.makedirs(art, exist_ok=True)
                open(os.path.join(art, "seed.txt"), "w").write("%d\n" % SEED)
                open(os.path.join(art, "case_%d.alir" % k), "wb").write(data)
            print("FUZZ COMPILER DIAGNOSTIK HILANG case", k, "from", sample, file=sys.stderr)
            print(p.stderr[:300], file=sys.stderr)
            fails += 1
finally:
    shutil.rmtree(work, ignore_errors=True)
print("fuzz compiler: %d mutasi, %d gagal (seed %d)" % (N, fails, SEED))
if fails:
    print("reproduksi: python3 v3/tests/fuzz_compiler.py ./v3/build/alir-v3 %d %d" % (N, SEED), file=sys.stderr)
sys.exit(1 if fails else 0)
