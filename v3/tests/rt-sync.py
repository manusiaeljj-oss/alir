#!/usr/bin/env python3
"""Penjaga sinkronisasi teks runtime C tertanam di v3/src/rt_text.flow.

Keputusan ADR 0019 opsi (B): header/wrapper C dan salinan teks tertanam tetap
diduplikasi, tetapi tes ini gagal bila isinya berbeda setelah escape Alir
dinormalisasi.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
V3 = ROOT / "v3"
FLOW = V3 / "src" / "rt_text.flow"

STATE_RE = re.compile(
    r'^state (RF_TXT_\d+|CL_HDR_\d+|CL_WRP_\d+): teks = "((?:[^"\\]|\\.)*)";\s*$',
    re.M,
)


def decode_alir_str(s):
    out = bytearray()
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c != "\\":
            out.extend(c.encode("utf-8"))
            i += 1
            continue
        i += 1
        if i >= n:
            raise ValueError("escape terpotong")
        e = s[i]
        if e == "n":
            out.append(10)
            i += 1
        elif e == "r":
            out.append(13)
            i += 1
        elif e == "t":
            out.append(9)
            i += 1
        elif e == "0":
            out.append(0)
            i += 1
        elif e == "\\":
            out.append(92)
            i += 1
        elif e == '"':
            out.append(34)
            i += 1
        elif e == "x":
            if i + 2 >= n:
                raise ValueError("escape \\x tidak lengkap")
            out.append(int(s[i + 1:i + 3], 16))
            i += 3
        else:
            raise ValueError("escape tidak dikenal: \\" + e)
    return bytes(out)


def main():
    text = FLOW.read_text(encoding="utf-8")
    groups = {}
    for m in STATE_RE.finditer(text):
        name = m.group(1)
        prefix, idx = name.rsplit("_", 1)
        groups.setdefault(prefix, {})[int(idx)] = decode_alir_str(m.group(2))

    spec = [
        ("RF_TXT", [V3 / "src" / "alir_float_rt.h", V3 / "src" / "alir_float_wrap.c"]),
        ("CL_HDR", [V3 / "src" / "alir_coll_rt.h"]),
        ("CL_WRP", [V3 / "src" / "alir_coll_wrap.c"]),
    ]
    bad = 0
    for prefix, files in spec:
        parts = groups.get(prefix, {})
        expected_files = sorted(parts)
        if expected_files != list(range(len(parts))) or not parts:
            print("rt-sync FAIL: indeks %s tidak berurutan/kosong: %r" %
                  (prefix, expected_files), file=sys.stderr)
            bad += 1
            continue
        embedded = b"".join(parts[i] for i in range(len(parts)))
        disk = b"".join(p.read_bytes() for p in files)
        if embedded != disk:
            print("rt-sync FAIL: %s (%d byte tertanam) != %s (%d byte)" %
                  (prefix, len(embedded), ", ".join(str(p.relative_to(ROOT)) for p in files),
                   len(disk)), file=sys.stderr)
            lim = min(len(embedded), len(disk))
            pos = next((i for i in range(lim) if embedded[i] != disk[i]), lim)
            print("  perbedaan pertama di offset %d: tertanam=%r disk=%r" %
                  (pos, embedded[pos:pos + 40], disk[pos:pos + 40]), file=sys.stderr)
            bad += 1
        else:
            print("rt-sync: %s=%d byte OK" % (prefix, len(embedded)))
    if bad:
        return 1
    print("rt-sync: OK (header/wrapper == teks tertanam rt_text.flow)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
