# Alir v3.2 — harness compiler, tes, fuzz, bench, metrics, docs-check.
# Compiler v3 ditulis dalam Alir v0.x dan dibangun dari seed v0.2 beku
# (lihat docs/adr/0002-bahasa-implementasi-dan-bootstrap.md).

ROOT    := ..
CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Werror
# Seed v0.2 beku masih menghasilkan helper static tak terpakai; supresi ini
# hanya untuk bootstrap seed/stage-1 dari seed, bukan untuk C hasil v3.
SEED_CFLAGS ?= $(CFLAGS) -Wno-unused-function
SEED_OUT_CFLAGS ?= $(CFLAGS) -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-parentheses-equality
SEED    := build/seed
SEED_C  := $(ROOT)/selfhost/compiler.c

.PHONY: all seed compiler check test test-sanitize test-lexer-native test-rt-sync test-toolchain test-fuzz test-fuzz-long bench profile metrics docs docs-check dist-check release-check clean

all: seed compiler

seed: $(SEED)

$(SEED): $(SEED_C)
	@mkdir -p build
	$(CC) $(SEED_CFLAGS) $(SEED_C) -o $@

compiler: build/alir build/alir-v3

build/compiler.c: $(SEED) compiler.alir $(wildcard src/*.flow)
	@mkdir -p build
	./build/seed --fast compiler.alir > build/compiler.c

build/alir-v3: build/compiler.c
	$(CC) $(SEED_OUT_CFLAGS) -I. build/compiler.c -o build/alir-v3

build/alir: alir
	@mkdir -p build
	cp alir build/alir
	chmod +x build/alir

build/alir-canonical: compiler.c
	@mkdir -p build
	$(CC) $(CFLAGS) compiler.c -o build/alir-canonical

check: seed compiler build/alir-canonical
	@mkdir -p build
	./build/alir-v3 --kompat-v02 --emit-c compiler.alir > build/canonical.c
	cmp compiler.c build/canonical.c
	(cd . && ./build/alir-canonical --kompat-v02 --emit-c compiler.alir > build/canonical2.c)
	cmp compiler.c build/canonical2.c
	@echo "canonical compiler.c fixpoint OK"

test: $(SEED) compiler
	./tests/run.sh
	./tests/lexer-native.sh ./build/alir-v3

test-lexer-native: compiler
	./tests/lexer-native.sh ./build/alir-v3

test-sanitize: $(SEED)
	./tests/sanitize.sh

test-rt-sync:
	./tests/rt-sync.py

test-toolchain: compiler
	./tests/toolchain-symbols.sh

FUZZ_SEED ?= 1
FUZZ_SEEDS ?= 1 2 3 4 5
FUZZ_DIFF_N ?= 10
FUZZ_MUT_N ?= 20

test-fuzz: compiler build/alir-canonical
	@echo "fuzz seed=$(FUZZ_SEED) seeds=$(FUZZ_SEEDS) diff=$(FUZZ_DIFF_N) mut=$(FUZZ_MUT_N)"
	./tests/fuzz_diff.py ./build/alir-v3 $(FUZZ_DIFF_N) $(FUZZ_SEED)
	for s in $(FUZZ_SEEDS); do \
	    ALIR_CANONICAL=./build/alir-canonical ./tests/fuzz_compiler.py ./build/alir-v3 $(FUZZ_MUT_N) $$s || exit 1; \
	done
	./tests/diff_compiler.py ./build/alir-v3 ./build/alir-canonical

test-fuzz-long: compiler build/alir-canonical
	@echo "fuzz-long seed=$(FUZZ_SEED) seeds=$(FUZZ_SEEDS) diff=$(FUZZ_DIFF_N) mut=$(FUZZ_MUT_N)"
	./tests/fuzz_diff.py ./build/alir-v3 $(FUZZ_DIFF_N) $(FUZZ_SEED)
	for s in $(FUZZ_SEEDS); do \
	    ALIR_CANONICAL=./build/alir-canonical ./tests/fuzz_compiler.py ./build/alir-v3 $(FUZZ_MUT_N) $$s || exit 1; \
	done
	./tests/diff_compiler.py ./build/alir-v3 ./build/alir-canonical

bench: compiler
	python3 bench/run.py
	python3 bench/flat_check.py

profile: compiler
	python3 tests/profile.py

metrics:
	python3 tests/metrics.py --root $(ROOT)

docs: docs-check

docs-check:
	python3 tests/version-check.py
	python3 tests/docs-check.py --root $(ROOT)
	@echo "docs ok"

clean:
	rm -rf build

dist-check:
	$(ROOT)/v3/tests/dist-check.sh

release-check: compiler
	python3 tests/version-check.py
	python3 tests/docs-check.py --root $(ROOT)
	$(MAKE) check
	$(MAKE) -C $(ROOT) dist-check
	./tests/sanitize.sh
	$(MAKE) test-fuzz

