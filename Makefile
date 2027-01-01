CC ?= gcc
CFLAGS ?= -O3 -std=c11 -Wall -Wextra -Werror
.PHONY: all test clean
all: memprobe
memprobe: memprobe.c
	$(CC) $(CFLAGS) -pthread -o $@ $<
test: memprobe
	./memprobe selftest
	./memprobe latency 4 1 10000 64
	./memprobe copy 4 1 1
clean:
	rm -f memprobe
