# Alir self-hosting bootstrap

This directory contains the first step toward a compiler written in Alir.

- `stage0.c` — a small Alir v0.2 to C transpiler, written in C. This is only a
  build tool (the host stage); it is not the final compiler.
- `compiler.alir` — a compiler written in Alir v0.2. It compiles the small
  integer pipeline language (v0.1 subset) to C.
- `examples/` — a valid program, its expected output, and an invalid program.

## Pipeline language

A program is an integer followed by zero or more stages and a final `cetak`:

```
10 -> tambah 5 -> kali 2 -> cetak
```

Stages are `tambah`, `kurang`, `kali`, `bagi`, each taking one integer
argument. Expressions are evaluated left to right with nested parentheses.

## Build and test

```
./build.sh
./test.sh
```

`build.sh` compiles `stage0.c`, uses it to translate `compiler.alir` into
`compiler.c`, then compiles `compiler.c` into `alir-compiler`.

`test.sh` compiles `examples/program.flow`, runs the result and checks the
output, then checks that `examples/bad.flow` is rejected.

## Current limits

- `compiler.alir` handles only the v0.1 integer pipeline subset, not all of
  Alir v0.2.
- C is still the target language and stage0 is still written in C, so this is
  not full self-hosting yet.
- Generated code performs no runtime bounds checking, so memory-safety claims
  remain unproven.
