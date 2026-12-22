#!/usr/bin/env python3
"""Pastikan string versi konsisten di seluruh berkas rilis Alir."""
import os
import re
import sys

root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ver = open(os.path.join(root, "VERSION")).read().strip()
checks = [
    ("v3/README.md", "# Alir v%s" % ver),
    ("README.md", "v%s" % ver),
    ("CHANGELOG.md", "## v%s " % ver),
    ("MIGRATION.md", "v%s" % ver),
    ("v3/docs/spec.md", "**v%s " % ver),
]
bad = 0
for rel, needle in checks:
    p = os.path.join(root, rel)
    if not os.path.isfile(p):
        print("version-check: hilang: %s" % rel, file=sys.stderr)
        bad += 1
        continue
    if needle not in open(p, encoding="utf-8").read():
        print("version-check: %s tidak memuat %r" % (rel, needle), file=sys.stderr)
        bad += 1
if bad:
    sys.exit(1)
print("version-check: v%s konsisten" % ver)
