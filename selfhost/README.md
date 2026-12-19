# Alir self-hosting bootstrap

This directory contains the path from the Alir v0.1 baseline toward a
self-hosting Alir compiler.

- `stage0.c` — a small Alir v0.2 to C transpiler written in C. It is the host
  build stage only; it is not the final compiler and is not intended to compile
  untrusted input. Its successful compile path frees all lexer/parser/AST and
  output allocations; error paths exit through `die()` and leave reclamation to
  the OS. Import error messages do not echo the imported path.
- `compiler.alir` — a compiler written in Alir v0.2. It parses the full Alir
  v0.2 subset (state, arrays, structs including nested fields, enums,
  expressions, if/else, while, functions, builtins) and emits C. It also still
  accepts the v0.1 integer pipeline language.
- `compiler.c` — the checked-in bootstrap C produced by `compiler.alir` itself.
  A standalone build needs only this file plus GCC: no `stage0.c`, no Node.js.
- `examples/` — v0.1 pipeline examples (valid + invalid).
- `examples/v02/` — the v0.2 test corpus (18 programs with expected output).

## Alir v0.2 (native input)

`compiler.alir` accepts the v0.2 subset described in `DESIGN.md` §4:

```
state n: int = 5;
state total: int = 0;
state i: int = 0;
selama (i < n) {
    total = total + i;
    i = i + 1;
}
cetak(total);

fungsi kuadrat(x: int) -> int {
    kembali x * x;
}
cetak(kuadrat(7));
```

Declarations use `state name: int`, `state name: teks`, `state name: bool`,
`state name: int[N]`, or `state name: NamaStruktur`; functions use
`fungsi name(a: int, b: bool) -> bool` (`int`, `teks`, `bool`, struct, and
enum parameter/return types are checked); control flow
uses `jika` / `selain jika` / `selain` and `selama`. Comparisons and `&& || !`
produce `bool`; `benar`/`salah` are the boolean literals. Builtins: `cetak`, `cetak_teks`, `tulis_teks`,
`tulis_galat`, `tulis_galat_int`, `tulis_byte`, `tulis_arr`, `panjang`, `byte_teks`,
`teks_eq(a, b)`, `baca_file(path, arr, kapasitas)`, `arg`, `argc`, `keluar`.
`teks_eq` compares two `teks` values and returns `bool`.

Structs are declared before use and hold `int`, `teks`, `bool`, or earlier
struct types as fields:

```
struktur Titik {
    x: int;
    y: int;
    nama: teks;
}

state p: Titik;
p.x = 3;
p.y = 4;
cetak(p.x + p.y);
state q: Titik;
q = p;
```

A struct is a fixed C value type; whole-struct assignment and calls copy the
struct value. Struct parameters, return values, and nested struct fields are
supported. Aggregate initializers work in `state` declarations:

```
state p: Titik = {3, 4};
state a: int[4] = {1, 2};          /* a[2] and a[3] are zero */
state k: Kotak = {{1, 2}, {3, 4}};
state ps: Titik[2] = {{10, 20}, {30}};
```

Initializers are positional, may be shorter than the type, and support nested
lists for struct fields. Array fields are still rejected in v0.2; only
one-dimensional `int[]` and `struct[]` arrays can be initialized.

Enums are C-style named variants and are declared before use:

```
enum Warna {
    Merah,
    Hijau,
    Biru
}
state w: Warna = Hijau;
jika (w == Hijau) {
    cetak(1);
}
```

Variants are bare names (`Merah`, not `Warna.Merah`) and are numbered from
zero, so an uninitialized enum variable equals its first variant. Enum
parameters and return values are supported; equality requires the same enum
type. Enums are rejected in arithmetic, conditions, indexing, `cetak`, and
arrays, and cannot be mixed with `int`. Enum fields inside structs are
supported.

## v0.1 pipeline (legacy input)

Still supported for compatibility: an integer followed by `tambah/kurang/kali/bagi`
stages and `cetak`:

```
10 -> tambah 5 -> kali 2 -> cetak
```

## Build and test

```
./build.sh           # stage0 -> build/compiler.dev.c -> alir-compiler (dev)
./standalone.sh      # gcc compiler.c -> build/alir-standalone (no stage0/JS)
./test.sh            # v0.1 pipeline + compiler.c fixpoint
./test-v02.sh        # v0.2 corpus, compared against stage0
./test-m4.sh         # runtime bounds/byte_teks/tulis_arr/baca_file checks
./test-diagnostics.sh # runtime errors report source line `(baris N)`
./test-builtins.sh   # tulis_byte/keluar range (0..255) and reserved names
./test-types.sh      # static int/teks/bool/struct/array type and arity checks
./test-arith.sh      # checked add/sub/mul/div/mod and negation
./test-eval-order.sh # left-to-right operand/argument evaluation (O0..O3, fast)
./test-capacity.sh   # documented capacity-limit differences between compilers
./test-standalone.sh # standalone tree: no stage0.c, no JS, full corpus+checks
./test-sanitize.sh   # compiler + programs under ASan/UBSan (UBSan-only fallback)
```

`make test-all` runs all of the above except the sanitizer pass; `make
test-sanitize` runs the sanitizer suite.

`test-v02.sh` compiles every `examples/v02/*.flow` with both `alir-compiler`
and `stage0`, builds both outputs with `-Werror`, runs them, and checks that
their stdout matches and equals the `.expected` file. `test-m4.sh` checks
runtime bounds failures, compile-time rejection of constant out-of-range
indices, and valid programs with both compilers (exit status, stdout, stderr). `test-arith.sh` does the same for integer overflow,
division/modulo by zero, `INT64_MIN`, and valid arithmetic.
`test-diagnostics.sh` checks that runtime failures in default mode report the
source statement line as `(baris N)` (including `jika`/`selama` conditions,
callee lines, and global initializers), and that `--fast` emits no line
tracking.
`test-types.sh` accepts valid `int`/`teks`/`bool`/struct/enum/array programs
and rejects mixed types, wrong arity, wrong argument/return types,
array-as-value, invalid indexing, unknown names, duplicate declarations,
recursive/forward structs, invalid array element types, and unsupported
struct/enum forms, and invalid aggregate initializers in both compilers.
`test-eval-order.sh` checks left-to-right evaluation of calls in arithmetic,
relational/equality chains, nested/struct/pointer/list arguments and array
builtins in default and `--fast` modes at `-O0`..`-O3`. `test-capacity.sh`
locks the known capacity differences listed under Current limits.
`test-standalone.sh` copies only `compiler.alir`, `compiler.c`, and the
examples into a temp tree, builds with GCC, verifies the compiler reproduces
its own bootstrap C byte-for-byte, then runs the v0.1/v0.2/M4/arithmetic
checks with no `stage0.c` or JavaScript present.

## Self-hosting status

- M2: `compiler.alir` compiles the full v0.2 subset (state, arrays, structs, if/else,
  while, functions, builtins). Verified by the v0.2 corpus.
- M3: `compiler.alir` compiles itself. Stage-1 output and Stage-2 output are
  byte-identical (fixpoint), and the Stage-2 binary compiles programs correctly.
- M4: generated code checks every array index at runtime (`alir_idx`), plus
  `byte_teks`, `tulis_arr`, and `baca_file` capacity/read errors. `baca_file`
  returns `-1` on open, read, or capacity failure; in the default checked mode
  out-of-range array accesses exit with a clear diagnostic. This is not a
  general memory-safety guarantee: `--fast` disables runtime checks, raw
  pointers/FFI bypass them, and metadata keyed by raw addresses cannot detect
  stale handles or pointers after their address is reused.
- M4 static bounds: a constant index expression (integer literals, unary
  minus, and fully parenthesized `+ - * / %` arithmetic such as `buf[2 + 3]`
  or `buf[(2 + 3) * 2]`) that is outside a known array size is rejected during
  compilation in both compilers. Range proofs for loop indices (`buf[i]`,
  `buf[i + 1]`, `buf[i * 2]`, `buf[i / 2]`, `buf[i % 3]`) elide the runtime
  check when the computed interval fits the array; unproven indices keep it.
- M4 arithmetic: `+`, `-`, `*`, `/`, `%`, and unary `-` go through checked
  helpers (`alir_addsub`, `alir_muldivmod`, `alir_neg`). Overflow, division or
  modulo by zero, and `INT64_MIN / -1` exit with a clear error instead of
  invoking C undefined behavior.
- M4 fast mode (opt-in): `--fast` (accepted by `alir-compiler`, `stage0`, and
  the standalone binary) emits raw C operators and raw `[index]` accesses
  instead of the checked helpers, removing all runtime overflow, division, and
  bounds checks for maximum performance. The default remains fully checked.
- Generated identifiers are prefixed with `u_` in both compilers so user names
  cannot collide with runtime helpers, C keywords, or C math/libc builtins
  (`log`, `sin`, `exp`, ...).
- Diagnostics from both compilers carry source line numbers
  (`compiler: line N: ...`); stage0 also checks builtin arity.
- Top-level `state` declarations are pre-scanned and declared before the
  functions, so a function may refer to a global declared later in the file.
- Both parsers cap expression nesting at 256 and report
  `expression too deeply nested` instead of overflowing the stack.
- M7: `bool` type. `benar`/`salah` literals; `< > <= >=` on `int` and
  `== !=` on matching `int`/`bool` produce `bool`; `&& || !` require `bool`;
  conditions accept `int` or `bool`; `bool` is rejected in arithmetic,
  indexing, and integer builtins.
- `teks_eq(a, b)` compares two `teks` values (byte equality via `strcmp`),
  returns `bool`, and is checked statically for arity and argument types.
- M8: structs. `struktur Nama { field: int|teks|bool; }` declares a value type;
  struct variables are global or local, fields are read/written with `p.field`,
  and whole-struct assignment copies all fields. Structs must be declared
  before use; array fields and structs in conditions/arithmetic are rejected.
- M10: struct functions. Struct values may be passed to and returned from
  functions by value; parameter mutation does not change the caller's value.
  Struct return types are emitted in C prototypes and definitions, and field
  assignment through a temporary call result is rejected.
- M11: nested struct fields. A struct may contain a field of an earlier
  struct type (`k.awal.x`), and whole-field assignment copies the inner struct.
  Recursive structs and forward references are rejected.
- M12: arrays of structs. `state ps: Titik[N];` works globally and locally
  (locals are zero-initialized); `ps[i].field` reads and writes, nested field
  chains work, `ps[i] = q` / `q = ps[i]` copy whole elements, and `ps[0]` may
  be passed to a struct parameter. Bounds checks and constant-index rejection
  apply as for `int[]`. Arrays of `bool`/`teks`/`enum`, array fields, and
  `int`-only builtins (`tulis_arr`, `baca_file`) on struct arrays are rejected.
- M13: aggregate initializers. `state p: Titik = {3, 4};`,
  `state a: int[4] = {1, 2};`, and `state ps: Titik[2] = {{10, 20}, {30}};`
  initialize positionally, zero-fill missing elements, and support nested
  lists for struct fields. Initializer lists are only valid in `state`
  declarations; array initializers must be lists; excess elements and scalar
  lists are rejected.
- M14: enum fields. A struct may contain a field of an earlier enum type
  (`w: Warna;`); the field supports initialization, assignment, equality,
  whole-struct copy, and `k.w` access. Enums are still rejected in arithmetic,
  conditions, indexing, `cetak`, and arrays.
- M9: enums. `enum Nama { Varian1, Varian2 }` declares a value type with
  zero-based variants; variables are global or local, variants are used as bare
  names, and enums may be function parameters/returns. Enums must be declared
  before use; variants are unique across all enums. Equality requires the same
  enum type; arithmetic, conditions, `cetak`, arrays, and
  mixing with `int` are rejected.
- M6: static type system. `int` and `teks` are distinct; `teks[N]` is
  rejected; builtin and user-function arity/type are checked; assignment,
  initializer, and `kembali` types must match; same-scope redeclarations are
  rejected; unknown variables/functions are rejected. This closes the
  `tulis_teks(1)` integer-to-pointer hole at compile time.
- M5: standalone build. `compiler.c` is checked in, so building the compiler
  needs only GCC — no `stage0.c` and no Node.js. The standalone binary
  reproduces `compiler.c` byte-for-byte from `compiler.alir`.

## Current limits

- C is still the target language, so building generated programs (and the
  compiler itself) still needs GCC. M5 removes `stage0.c` and JS from the
  normal build, not the C compiler.
- Generated C uses GNU extensions: GNU statement expressions `({ ... })` for
  left-to-right evaluation temporaries (both compilers emit them) and
  `__attribute__((...))` in the generated runtime. A GCC/Clang-compatible C
  frontend is required (`-std=c11` on GCC/Clang still accepts these
  extensions); a strict ISO C compiler without GNU extensions is not supported.
- `stage0.c` remains as a development/regeneration path; it is not required by
  `standalone.sh` and is not hardened for compiling untrusted source (some
  diagnostics may echo source tokens, though import-path errors no longer echo
  the path).
- Static bounds checking folds constant arithmetic (including parentheses,
  such as `buf[(2 + 3) * 2]`) and proves simple loop-index ranges (`buf[i]`,
  `buf[i + 1]`, `buf[i * 2]`, `buf[i / 2]`, `buf[i % 3]`) to elide the runtime
  check. More complex index expressions still reach the runtime check, and
  range proofs for variables not derived from a loop counter are not attempted.
- Conditions still accept `int` for compatibility (`while (1)`), so `bool` is
  not yet the only condition type.
- Text equality uses the `teks_eq(a, b)` builtin; `==` on `teks` is still
  rejected.
- Structs are flat by value: fields may be `int`, `teks`, `bool`, an earlier
  enum, or an earlier struct type; arrays of structs are supported, while
  recursive structs and array fields are rejected. Aggregate initializers for
  structs and one-dimensional arrays are supported. Struct copies include the
  `teks` pointer, not the string contents.
- Enums are flat C-style variants: no explicit discriminant values, pattern
  matching, or payloads yet; enum fields in structs are supported.
- Heap strings (`alokasi_teks`, `teks_salin`, `teks_gabung`, `bebas_teks`,
  `teks_dari_arr`) and top-level modules (`impor "lib.flow";`, relative to the
  importing file, transitive, once per path, cycle and duplicate-name errors)
  are supported; `test-modules.sh` covers them. `bebas_teks` accepts only a
  text variable, clears that variable after freeing, and rejects string
  literals or call results at compile time; runtime metadata also rejects
  freed-text aliases and non-heap frees. `alok` records the allocation size so
  `ptr_set`/`ptr_byte` reject out-of-bounds offsets and stale pointers;
  `test-builtins.sh` and `test-ffi.sh` cover them.
  Runtime metadata is keyed by raw addresses, so handles intentionally remain
  raw `char *`/`void *` values for C FFI and string literals. **ABA decision:**
  if the allocator reuses a freed address for a new object, a dangling `teks`
  alias, `daftar_int` handle, or `alok` pointer cannot be distinguished from a
  valid reference to that new object—it can appear to become valid again. We
  do not close this window in this milestone. Quarantine (never reusing freed
  addresses) would grow memory by cumulative freed bytes, unbounded for
  long-lived loops/servers, while bounded quarantine only delays reuse and
  leaves an ABA window. Generation tags would require changing the handle
  representation (pointer+generation or indexed handle table), breaking the
  FFI `ptr`/`teks` ABI and string literal semantics and adding indirection or
  checks on every access. The runtime therefore guarantees rejection of
  use-after-free/double-free only until the address is reused;
  `test-ffi.sh`, `test-builtins.sh`, and `test-daftar.sh` cover both rejection
  before reuse and ABA aliasing after reuse in non-sanitizer builds (ASan
  quarantine can hide reuse).
  `test-soundness.sh` covers interval-analysis soundness and guarded
  bounds-check elision for both compilers.
- Capacity limits are not all identical between the two compilers.
  `compiler.alir` rejects the 513th function (`too many functions`, max 512)
  while `stage0` accepts it. `stage0` rejects 2048 local variables (2048-entry
  `Checker` table, `too many variables`; 2047 are accepted) while
  `compiler.alir` accepts them up to its 8192-entry symbol table.
  `compiler.alir` rejects a flat expression of 128 terms and beyond
  (`expression too complex`, max 127 terms; per-level buffer limits also
  apply) while `stage0` accepts it. `stage0` rejects a 300-branch `selain jika`
  chain (`block nesting too deep`, checker depth limit 128) while
  `compiler.alir` accepts it. Both still limit nested expression depth to 256.
  These differences come from two separate parser/checker/codegen
  implementations with different static tables; every capacity or semantic
  change must be mirrored and tested in both compilers (double maintenance
  cost). `test-capacity.sh` locks the current boundaries.
- No generics yet; arrays hold `int` or struct values and are not first-class
  values.

## Rust oracle (optional)

`rust-oracle/` runs a per-case differential check: every case in
`cases.txt` pairs an Alir program with an equivalent Rust program. The
script compiles Alir through `compiler.alir` + GCC, compiles the Rust
program with `rustc -O`, runs both in isolated working directories, and
compares exit status, stdout, and stderr.

Rust programs call the checked helpers in `runtime.rs`, which mirror
`alir_addsub`/`alir_muldivmod`/`alir_neg`/`alir_idx`/`byte_teks`/`tulis_arr`,
so overflow, division by zero, and bounds failures must match exactly.

Requires `rustc` (rustup toolchain; the VS Code rust-analyzer extension
uses the same toolchain). Run:

    ./selfhost/rust-oracle/run.sh
    make rust-oracle

To add a case, append a section to `cases.txt`:

    == group/name
    -- alir
    cetak(2 + 3);
    -- rust
    println!("{}", alir_add(2, 3));

Compile-time rejection cases stay in `test-m4.sh`/`test-types.sh`; this
harness compares runtime behavior only.
