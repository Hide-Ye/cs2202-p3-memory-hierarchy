CC ?= cc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic
SOURCES = src/csim.c src/cache.c src/threec.c
HEADERS = src/cache.h src/threec.h

.PHONY: all test test-cachegrind

all: build/csim

build/csim: $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $(SOURCES) $(LDLIBS)

test: build/csim
	bash tests/check-reference.sh ./build/csim
	bash tests/check-hierarchy.sh ./build/csim
	bash tests/check-victim.sh

test-cachegrind: build/csim
	bash tests/check-cachegrind.sh
