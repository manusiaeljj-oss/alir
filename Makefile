CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror
PROGRAM_CFLAGS = -std=c11 -O3 -Wall -Wextra -Werror

# Jalur v0.1 (arsip) ada di legacy/v0.1/. Compiler aktif ada di selfhost/.
LEGACY = legacy/v0.1

.PHONY: all demo test clean selfhost selfhost-test test-all test-sanitize test-stdlib test-http rust-oracle bench dist dist-check release-check

all: selfhost

# --- Arsip v0.1 (pipeline demo + transpiler JS) ---------------------------

$(LEGACY)/alir-bootstrap: $(LEGACY)/bootstrap.c
	$(CC) $(CFLAGS) $(LEGACY)/bootstrap.c -o $(LEGACY)/alir-bootstrap

$(LEGACY)/bootstrap-generated.c: $(LEGACY)/alir-bootstrap $(LEGACY)/bootstrap.flow
	$(LEGACY)/alir-bootstrap $(LEGACY)/bootstrap.flow $(LEGACY)/bootstrap-generated.c

$(LEGACY)/bootstrap-program: $(LEGACY)/bootstrap-generated.c
	$(CC) $(PROGRAM_CFLAGS) $(LEGACY)/bootstrap-generated.c -o $(LEGACY)/bootstrap-program

demo: $(LEGACY)/bootstrap-program
	printf 'AAB' | $(LEGACY)/bootstrap-program

test:
	node --test $(LEGACY)/transpiler.test.js

clean:
	rm -f $(LEGACY)/alir-bootstrap $(LEGACY)/bootstrap-generated.c $(LEGACY)/bootstrap-program

# --- Compiler aktif (v0.2, self-hosting) ----------------------------------

selfhost:
	./selfhost/standalone.sh

selfhost-test:
	./selfhost/test-standalone.sh
	./selfhost/test-audit.sh
	./selfhost/test-types.sh

test-all:
	./selfhost/test.sh
	./selfhost/test-v02.sh
	./selfhost/test-modules.sh
	./selfhost/test-arith.sh
	./selfhost/test-eval-order.sh
	./selfhost/test-m4.sh
	./selfhost/test-diagnostics.sh
	./selfhost/test-builtins.sh
	./selfhost/test-ffi.sh
	./selfhost/test-daftar.sh
	./selfhost/test-soundness.sh
	./selfhost/test-types.sh
	./selfhost/test-capacity.sh
	./selfhost/test-standalone.sh

test-sanitize:
	./selfhost/test-sanitize.sh

test-stdlib:
	./stdlib/test_teks.sh
	./stdlib/test_json.sh

test-http:
	./examples/http-server/stress_test.sh

rust-oracle:
	./selfhost/rust-oracle/run.sh

bench:
	./bench/run.sh

# --- Integritas rilis v3.2 -------------------------------------------------
dist:
	./dist.sh

dist-check:
	./v3/tests/dist-check.sh

release-check:
	python3 v3/tests/version-check.py
	make -C v3 docs-check
	$(MAKE) dist-check
	make -C v3 check
	make -C v3 test
	make -C v3 test-sanitize
	make -C v3 test-fuzz
	@echo "release-check: OK"

metrics:
	make -C v3 metrics

docs-check:
	make -C v3 docs-check
