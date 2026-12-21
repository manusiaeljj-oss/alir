#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
version="$(tr -d '[:space:]' < "$here/VERSION")"
name="alir-$version"
dest="$here/dist/$name"

rm -rf "$here/dist"
mkdir -p "$dest/example"

cp "$here/selfhost/compiler.c" "$dest/"
cp "$here/selfhost/compiler.alir" "$dest/"
cp "$here/LICENSE" "$dest/"
cp "$here/release/Makefile" "$here/release/release-check.sh" "$dest/"
cp "$here/release/README.md" "$dest/"
cp "$here/release/example/main.alir" "$dest/example/"

tar -C "$here/dist" -czf "$here/dist/$name.tar.gz" "$name"
echo "built $here/dist/$name.tar.gz"
