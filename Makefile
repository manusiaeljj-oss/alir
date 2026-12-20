CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror
PROGRAM_CFLAGS = -std=c11 -O3 -Wall -Wextra -Werror

.PHONY: all demo test clean selfhost selfhost-test test-all test-sanitize test-stdlib test-http rust-oracle bench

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
