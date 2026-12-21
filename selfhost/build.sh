#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

mkdir -p "$here/build"

# Seed: compiler.c yang di-commit (hasil self-host sebelumnya).
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$here/compiler.c" -o "$here/build/alir-seed"
"$here/build/alir-seed" "$here/compiler.alir" > "$here/build/compiler.dev.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$here/build/compiler.dev.c" -o "$here/alir-compiler"

echo "built $here/alir-compiler"
