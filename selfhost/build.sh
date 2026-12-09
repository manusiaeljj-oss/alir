#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

mkdir -p "$here/build"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$here/stage0.c" -o "$here/stage0"
"$here/stage0" "$here/compiler.alir" "$here/build/compiler.dev.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror "$here/build/compiler.dev.c" -o "$here/alir-compiler"

echo "built $here/alir-compiler"
