#!/usr/bin/env python3
"""Pemeriksa dokumentasi Alir: path yang disebut dokumen harus ada.

Dipakai `make docs-check` dan `make dist-check`. Mode --paths-only hanya
memeriksa keberadaan path (tidak memerlukan build compiler).
"""
import argparse
import glob
import os
import re
import sys

PATH_RE = re.compile(
    r'(?<![A-Za-z0-9_./-])'
    r'((?:v3|lib|selfhost|stdlib|examples|legacy|bench|release|assets|\.github)/'
    r'[A-Za-z0-9_./*-]+)'
)
TOP_RE = re.compile(
    r'`(LICENSE|CHANGELOG\.md|MIGRATION\.md|RELEASING\.md|ROADMAP\.md|'
    r'VERSION|Makefile|dist\.sh)`'
)
IGNORE_PREFIXES = ("dist/", "build/")


def doc_files(root):
    names = ["README.md", "CHANGELOG.md", "MIGRATION.md", "ROADMAP.md",
             "RELEASING.md", "Makefile", "v3/README.md", "v3/Makefile",
             "v3/docs/spec.md", "v3/docs/harness.md", "v3/docs/review-v3.1.md"]
    names += sorted(glob.glob(os.path.join(root, "v3", "docs", "adr", "*.md")))
    out = []
    for n in names:
        p = n if os.path.isabs(n) else os.path.join(root, n)
        if os.path.isfile(p) and p not in out:
            out.append(p)
    return out


def check_paths(root):
    errors = []
    checked = set()
    for doc in doc_files(root):
        try:
            text = open(doc, encoding="utf-8").read()
        except OSError as e:
            errors.append("tidak dapat membaca %s: %s" % (doc, e))
            continue
        shown = os.path.relpath(doc, root)
        for m in PATH_RE.finditer(text):
            rel = m.group(1).rstrip(".,;:)")
            if rel.startswith(IGNORE_PREFIXES) or "/build/" in rel or rel.startswith("dist/"):
                continue
            if rel.endswith(".tar.gz"):
                continue
            key = (shown, rel)
            if key in checked:
                continue
            checked.add(key)
            cand = [os.path.join(root, rel), os.path.join(os.path.dirname(doc), rel)]
            def exists_any(base):
                if any(c in rel for c in "*?["):
                    return bool(glob.glob(base))
                return os.path.exists(base)
            if not any(exists_any(c) for c in cand):
                errors.append("%s: path tidak ada: %s" % (shown, rel))
        for m in TOP_RE.finditer(text):
            rel = m.group(1)
            key = (shown, rel)
            if key in checked:
                continue
            checked.add(key)
            if not os.path.exists(os.path.join(root, rel)):
                errors.append("%s: berkas tidak ada: %s" % (shown, rel))
    return errors


def check_adr_list(root):
    errors = []
    adr_dir = os.path.join(root, "v3", "docs", "adr")
    if not os.path.isdir(adr_dir):
        return errors
    adrs = sorted(os.listdir(adr_dir))
    readme = os.path.join(root, "v3", "README.md")
    if not os.path.isfile(readme):
        readme = os.path.join(root, "README.md")
    text = open(readme, encoding="utf-8").read() if os.path.isfile(readme) else ""
    for adr in adrs:
        if adr.endswith(".md") and adr not in text:
            errors.append("ADR tidak terdaftar di README: v3/docs/adr/%s" % adr)
    return errors


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--paths-only", action="store_true")
    args = ap.parse_args()
    root = os.path.abspath(args.root)
    errors = check_paths(root)
    if not args.paths_only:
        errors += check_adr_list(root)
        # Pemeriksaan angka metrics ditambahkan di Fase 3.
        metrics_checker = os.path.join(root, "v3", "tests", "metrics_check.py")
        if os.path.isfile(metrics_checker):
            import subprocess
            r = subprocess.run([sys.executable, metrics_checker, "--root", root])
            if r.returncode != 0:
                errors.append("angka metrics di dokumen tidak cocok (metrics_check)")
    if errors:
        for e in errors:
            print("docs-check: " + e, file=sys.stderr)
        return 1
    print("docs-check: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
