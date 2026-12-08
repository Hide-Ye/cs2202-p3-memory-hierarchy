CC ?= cc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic

.PHONY: all test

all: build/csim

build/csim: src/csim.c src/cache.c src/cache.h
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ src/csim.c src/cache.c $(LDLIBS)

test: build/csim
	bash tests/check-reference.sh ./build/csim
