#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
version="$(tr -d '[:space:]' < "$here/VERSION")"
name="alir-$version"

if [[ "$version" == 3.* ]]; then
    dest="$here/dist/$name"
    rm -rf "$here/dist"
    mkdir -p "$dest/selfhost" "$dest/v3"
    cp "$here/LICENSE" "$dest/"
    cp "$here/CHANGELOG.md" "$here/MIGRATION.md" "$dest/"
    cp "$here/v3/README.md" "$dest/README.md"
    cp "$here/selfhost/compiler.c" "$here/selfhost/compiler.alir" "$dest/selfhost/"
    cp -R "$here/selfhost/examples" "$dest/selfhost/"
    cp "$here/v3/compiler.alir" "$here/v3/compiler.c" "$here/v3/Makefile" "$here/v3/alir" "$dest/v3/"
    cp -R "$here/v3/src" "$here/v3/docs" "$here/v3/tests" "$here/v3/stdlib" "$dest/v3/"
    # compiler.c kanonik (tracked) = hasil v3 compile compiler.alir.
    if [ ! -s "$here/v3/compiler.c" ]; then
        echo "dist: v3/compiler.c kanonik hilang" >&2
        exit 1
    fi
    cp "$here/v3/compiler.c" "$dest/v3/compiler.c"
    tar -C "$here/dist" -czf "$here/dist/$name.tar.gz" "$name"
    echo "built $here/dist/$name.tar.gz"
    exit 0
fi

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
