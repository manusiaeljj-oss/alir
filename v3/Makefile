# Alir v3.0 — phase 0 harness.
# Compiler v3 akan ditulis dalam Alir v0.x dan dibangun dari seed v0.2
# (lihat docs/adr/0002-bahasa-implementasi-dan-bootstrap.md).

ROOT    := ..
CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wno-unused-function
SEED    := build/seed
SEED_C  := $(ROOT)/selfhost/compiler.c

.PHONY: all seed compiler check test test-sanitize test-fuzz bench docs docs-check dist-check clean

all: seed compiler

seed: $(SEED)

$(SEED): $(SEED_C)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SEED_C) -o $@

compiler: build/alir build/alir-v3

build/compiler.c: $(SEED) compiler.alir $(wildcard src/*.flow)
	@mkdir -p build
	./build/seed compiler.alir > build/compiler.c

build/alir-v3: build/compiler.c
	$(CC) -std=c11 -O2 -w build/compiler.c -o build/alir-v3

build/alir: alir
	@mkdir -p build
	cp alir build/alir
	chmod +x build/alir

check: seed compiler
	@mkdir -p build
	./build/alir-v3 --kompat-v02 --emit-c compiler.alir > build/canonical.c
	cmp compiler.c build/canonical.c
	$(CC) -std=c11 -O2 -w compiler.c -o build/alir-canonical
	(cd . && ./build/alir-canonical --kompat-v02 --emit-c compiler.alir > build/canonical2.c)
	cmp compiler.c build/canonical2.c
	@echo "canonical compiler.c fixpoint OK"

test: $(SEED)
	./tests/run.sh

test-sanitize: $(SEED)
	./tests/sanitize.sh

test-fuzz: compiler
	./tests/fuzz_diff.py ./build/alir-v3 40 1
	./tests/fuzz_compiler.py ./build/alir-v3 80 1

bench: compiler
	python3 bench/run.py

docs:
	@for f in docs/spec.md docs/adr/*.md; do \
	  test -s "$$f" || { echo "missing: $$f" >&2; exit 1; }; \
	done
	@echo "docs ok"

clean:
	rm -rf build

dist-check:
	$(ROOT)/v3/tests/dist-check.sh

docs-check:
	python3 tests/docs-check.py --root $(ROOT)
