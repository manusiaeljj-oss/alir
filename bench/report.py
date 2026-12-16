#!/usr/bin/env python3
"""Turn raw benchmark timings into a table (median and spread, not just the minimum).

Input: a TSV of "program<TAB>implementation<TAB>microseconds" lines and an
environment file. Prints a table and, with --md PATH, writes it as Markdown.
"""
import argparse
import statistics
import sys
from collections import defaultdict

ORDER = ["alir-check", "alir-fast", "c-O2", "rust-O", "rust-O-overflow-checks", "go"]
LABEL = {"alir-check": "alir (checked)", "alir-fast": "alir --fast", "c-O2": "C -O2",
         "rust-O": "Rust -O", "rust-O-overflow-checks": "Rust -O +overflow-checks", "go": "Go"}


def load(path):
    data = defaultdict(lambda: defaultdict(list))
    for line in open(path):
        name, impl, us = line.rstrip("\n").split("\t")
        data[name][impl].append(int(us))
    return data


def cell(vals):
    if not vals:
        return "-"
    med = statistics.median(vals)
    spread = (max(vals) - min(vals)) / 2 / med * 100 if med else 0
    return f"{med / 1000:.1f} ms ±{spread:.0f}%"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("times")
    ap.add_argument("env")
    ap.add_argument("--md")
    a = ap.parse_args()
    data = load(a.times)
    impls = [i for i in ORDER if any(i in data[n] for n in data)]
    head = ["program"] + [LABEL[i] for i in impls] + ["alir-check / C"]
    rows = []
    for name in sorted(data):
        row = [name] + [cell(data[name].get(i, [])) for i in impls]
        c, k = data[name].get("c-O2"), data[name].get("alir-check")
        row.append(f"{statistics.median(k) / statistics.median(c):.2f}x" if c and k else "-")
        rows.append(row)
    widths = [max(len(r[i]) for r in [head] + rows) for i in range(len(head))]
    fmt = lambda r: "  ".join(x.ljust(w) for x, w in zip(r, widths))
    print(fmt(head))
    print(fmt(["-" * w for w in widths]))
    for r in rows:
        print(fmt(r))
    if a.md:
        env = open(a.env).read().strip().splitlines()
        with open(a.md, "w") as f:
            f.write("# Hasil benchmark\n\n")
            f.write("Median dari beberapa putaran; `±` adalah setengah rentang (maks-min) relatif terhadap median.\n")
            f.write("Dihasilkan oleh `make bench MD=1`. Angka hanya valid untuk mesin di bawah ini.\n\n")
            f.write("```\n" + "\n".join(env) + "\n```\n\n")
            f.write("| " + " | ".join(head) + " |\n|" + "|".join("---" for _ in head) + "|\n")
            for r in rows:
                f.write("| " + " | ".join(r) + " |\n")
            f.write("\nCatatan: C dan Rust (release) tidak mengecek overflow; `alir (checked)` mengecek "
                    "indeks, overflow, dan bagi nol. Kolom `Rust +overflow-checks` adalah pembanding yang setara.\n")
        print(f"\nwrote {a.md}")


if __name__ == "__main__":
    sys.exit(main())
