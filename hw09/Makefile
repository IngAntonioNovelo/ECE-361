# Use C11 and reject warnings so test builds catch compiler diagnostics.
CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -g
CPPFLAGS = -I.
SANFLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer

# These targets represent actions, not files with matching names.
.PHONY: all test memcheck clean

# The default build produces the public-interface test executable.
all: tests/test_ht

# Explicit header dependencies rebuild objects when the interface changes.
ht.o: ht.c ht.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c ht.c -o $@

tests/test_ht.o: tests/test_ht.c ht.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c tests/test_ht.c -o $@

# $^ expands to both object prerequisites; $@ is the executable target.
tests/test_ht: ht.o tests/test_ht.o
	$(CC) $(CFLAGS) $^ -o $@

# A failing test exit status makes make test fail as well.
test: tests/test_ht
	./tests/test_ht

# Compile both sources with instrumentation, leaving the normal binary separate.
tests/test_ht_san: ht.c ht.h tests/test_ht.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SANFLAGS) ht.c tests/test_ht.c -o $@

# Enable leak detection and stop at the first address or undefined-behavior error.
memcheck: tests/test_ht_san
	ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./tests/test_ht_san

# Remove generated objects/executables while retaining sources and documentation.
clean:
	rm -f ht.o tests/test_ht.o tests/test_ht tests/test_ht_san
