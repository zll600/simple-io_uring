CC = gcc
CFLAGS = -Wall -O2 -g
LDFLAGS = -luring

TARGETS = 01_basic_read 02_basic_write 03_batch_operations 04_file_copy 05_echo_server

all: $(TARGETS)

01_basic_read: 01_basic_read.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

02_basic_write: 02_basic_write.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

03_batch_operations: 03_batch_operations.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

04_file_copy: 04_file_copy.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

05_echo_server: 05_echo_server.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(TARGETS) *.o test_file_*.txt *.tmp output.txt copied_file.txt

test: all
	@echo "Running io_uring examples tests..."
	@./run_tests.sh

.PHONY: all clean test