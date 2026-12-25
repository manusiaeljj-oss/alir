#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
version="$(tr -d '[:space:]' < "$here/VERSION")"
name="alir-$version"
dest="$here/dist/$name"

if [[ "$version" != 3.* ]]; then
    echo "dist: hanya versi 3.x yang didukung skrip ini" >&2
    exit 1
fi
if [ ! -s "$here/v3/compiler.c" ]; then
    echo "dist: v3/compiler.c kanonik hilang" >&2
    exit 1
fi

rm -rf "$here/dist"
mkdir -p "$dest"

# Paket memuat seluruh pohon yang dirujuk dokumen, Makefile, dan CI
# (bench, tests, stdlib, examples, legacy, selfhost, .github), tanpa artefak build.
for item in LICENSE CHANGELOG.md MIGRATION.md README.md ROADMAP.md VERSION \
            Makefile dist.sh RELEASING.md assets .github bench examples legacy \
            release scripts skills selfhost stdlib v3 lib; do
    if [ -e "$here/$item" ]; then
        cp -R "$here/$item" "$dest/"
    fi
done

# README paket adalah panduan v3; README repo tetap ada sebagai v3/README.md.
cp "$here/v3/README.md" "$dest/README.md"

rm -rf "$dest/v3/build" "$dest/selfhost/build" "$dest/dist"
find "$dest" -name '*.o' -type f -delete 2>/dev/null || true

tar -C "$here/dist" -czf "$here/dist/$name.tar.gz" "$name"
echo "built $here/dist/$name.tar.gz"
