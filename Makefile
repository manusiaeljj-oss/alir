CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror
PROGRAM_CFLAGS = -std=c11 -O3 -Wall -Wextra -Werror

.PHONY: all demo test clean selfhost selfhost-test test-all test-sanitize rust-oracle bench fuzz

all: alir-bootstrap

alir-bootstrap: bootstrap.c
	$(CC) $(CFLAGS) bootstrap.c -o alir-bootstrap

bootstrap-generated.c: alir-bootstrap bootstrap.flow
	./alir-bootstrap bootstrap.flow bootstrap-generated.c

bootstrap-program: bootstrap-generated.c
	$(CC) $(PROGRAM_CFLAGS) bootstrap-generated.c -o bootstrap-program

demo: bootstrap-program
	printf 'AAB' | ./bootstrap-program

test:
	node --test transpiler.test.js

clean:
	rm -f alir-bootstrap bootstrap-generated.c bootstrap-program

selfhost:
	./selfhost/standalone.sh

selfhost-test:
	./selfhost/test-standalone.sh
	./selfhost/test-types.sh

test-all:
	./selfhost/test.sh
	./selfhost/test-v02.sh
	./selfhost/test-arith.sh
	./selfhost/test-m4.sh
	./selfhost/test-builtins.sh
	./selfhost/test-soundness.sh
	./selfhost/test-types.sh
	./selfhost/test-standalone.sh

test-sanitize:
	./selfhost/test-sanitize.sh

rust-oracle:
	./selfhost/rust-oracle/run.sh

bench:
	./bench/run.sh

# Differential fuzzing of bounds-check elision (see selfhost/fuzz/dfuzz.py).
# FUZZ_COUNT / FUZZ_SEED / FUZZ_BUDGET tune the run; exit 1 on any difference.
FUZZ_COUNT ?= 300
FUZZ_SEED ?= 1
FUZZ_BUDGET ?= 240
fuzz:
	CC=$(CC) python3 selfhost/fuzz/dfuzz.py --count $(FUZZ_COUNT) --seed $(FUZZ_SEED) --budget $(FUZZ_BUDGET)
