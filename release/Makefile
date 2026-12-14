ALIR := build/alir
CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror
PROGRAM_CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror

all: $(ALIR)

$(ALIR): compiler.c
	mkdir -p build
	$(CC) $(CFLAGS) compiler.c -o $@

build/main.c: example/main.alir $(ALIR)
	mkdir -p build
	$(ALIR) $< > $@

build/app: build/main.c
	$(CC) $(PROGRAM_CFLAGS) $< -o $@

demo: build/app
	./build/app

clean:
	rm -rf build

.PHONY: all demo clean
