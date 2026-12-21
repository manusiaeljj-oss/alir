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

# Verifikasi mandiri: fixpoint self-host + uji perilaku kecil.
check: $(ALIR)
	$(ALIR) compiler.alir > build/self.c
	cmp compiler.c build/self.c
	@echo "fixpoint OK"
	./release-check.sh $(ALIR) "$(CC)" "$(PROGRAM_CFLAGS)"

clean:
	rm -rf build

.PHONY: all demo check clean
