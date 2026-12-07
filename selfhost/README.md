# Alir self-hosting bootstrap

This directory contains the path from the Alir v0.1 baseline toward a
self-hosting Alir compiler.

- `stage0.c` — a small Alir v0.2 to C transpiler written in C. It is the host
  build stage only; it is not the final compiler.
- `compiler.alir` — a compiler written in Alir v0.2. It parses the full Alir
  v0.2 subset (state, arrays, expressions, if/else, while, functions, builtins)
  and emits C. It also still accepts the v0.1 integer pipeline language.
- `examples/` — v0.1 pipeline examples (valid + invalid).
- `examples/v02/` — the v0.2 test corpus (8 programs with expected output).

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

Declarations use `state name: int` or `state name: int[N]`; functions use
`fungsi name(a: int, b: int) -> int`; control flow uses `jika` / `selain jika`
/ `selain` and `selama`. Builtins: `cetak`, `cetak_teks`, `tulis_teks`,
`tulis_galat`, `tulis_byte`, `tulis_arr`, `panjang`, `byte_teks`,
`baca_file(path, arr, kapasitas)`, `arg`, `argc`, `keluar`.

## v0.1 pipeline (legacy input)

Still supported for compatibility: an integer followed by `tambah/kurang/kali/bagi`
stages and `cetak`:

```
10 -> tambah 5 -> kali 2 -> cetak
```

## Build and test

```
./build.sh       # stage0 -> compiler.c -> alir-compiler
./test.sh        # v0.1 pipeline tests
./test-v02.sh    # v0.2 corpus, compared against stage0
./test-m4.sh     # runtime bounds/byte_teks/tulis_arr/baca_file checks
./test-arith.sh  # checked add/sub/mul/div/mod and negation
```

`test-v02.sh` compiles every `examples/v02/*.flow` with both `alir-compiler`
and `stage0`, builds both outputs with `-Werror`, runs them, and checks that
their stdout matches and equals the `.expected` file. `test-m4.sh` compiles
out-of-bounds and valid programs with both compilers and checks exit status,
stdout, and stderr. `test-arith.sh` does the same for integer overflow,
division/modulo by zero, `INT64_MIN`, and valid arithmetic.

## Self-hosting status

- M2: `compiler.alir` compiles the full v0.2 subset (state, arrays, if/else,
  while, functions, builtins). Verified by the v0.2 corpus.
- M3: `compiler.alir` compiles itself. Stage-1 output and Stage-2 output are
  byte-identical (fixpoint), and the Stage-2 binary compiles programs correctly.
- M4: generated code checks every array index at runtime (`alir_idx`), plus
  `byte_teks`, `tulis_arr`, and `baca_file` capacity. Out-of-range access exits
  with a clear error instead of corrupting memory.
- M4 arithmetic: `+`, `-`, `*`, `/`, `%`, and unary `-` go through checked
  helpers (`alir_addsub`, `alir_muldivmod`, `alir_neg`). Overflow, division or
  modulo by zero, and `INT64_MIN / -1` exit with a clear error instead of
  invoking C undefined behavior.
- Generated identifiers are prefixed with `u_` so user names cannot collide
  with runtime helpers or C keywords.

## Current limits

- C is still the target language and `stage0.c` is still the C bootstrap, so
  the chain still needs a C compiler (`gcc`).
- Bounds checks are runtime checks; the compiler does not yet reject a constant
  out-of-range index at compile time.
