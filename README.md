# IO_URING Simple Examples

A collection of simple examples demonstrating the usage of Linux's io_uring asynchronous I/O interface. Since io_uring is Linux-specific and not available on macOS, these examples are designed to run in a Docker container.

## What is io_uring?

io_uring is a Linux kernel feature (since 5.1) that provides a fast and efficient asynchronous I/O interface. It uses two ring buffers (submission queue and completion queue) for communication between user space and kernel space, minimizing system calls and context switches.

## Prerequisites

- Docker Desktop (with support for Linux containers)
- Docker Compose
- For Apple Silicon Macs (M1/M2/M3), Docker will automatically use linux/arm64 images

## Quick Start

1. Build and start the Docker container:
```bash
docker-compose up -d --build
```

2. Enter the container:
```bash
docker-compose exec io_uring bash
```

3. Inside the container, compile all examples:
```bash
make clean && make all
```

4. Run the test suite:
```bash
./run_tests.sh
```

## Examples Included

### 1. Basic File Read (01_basic_read.c)
Demonstrates reading a file using io_uring with a single submission queue entry.
```bash
./01_basic_read test.txt
```

### 2. Basic File Write (02_basic_write.c)
Shows how to write data to a file asynchronously using io_uring.
```bash
./02_basic_write output.txt "Hello io_uring!"
```

### 3. Batch Operations (03_batch_operations.c)
Demonstrates submitting multiple I/O operations in a single batch for improved performance.
```bash
./03_batch_operations
```

### 4. File Copy (04_file_copy.c)
Compares traditional synchronous file copy with io_uring-based asynchronous copy, showing performance differences.
```bash
./04_file_copy source.txt destination.txt
```

### 5. TCP Echo Server (05_echo_server.c)
A simple TCP echo server using io_uring for network I/O operations.
```bash
# Terminal 1: Start the server
./05_echo_server

# Terminal 2: Connect with telnet or netcat
telnet localhost 8080
# or
echo "Hello!" | nc localhost 8080
```

## Key io_uring Concepts Demonstrated

- **Ring Buffers**: Submission Queue (SQ) and Completion Queue (CQ)
- **Zero-copy operations**: Reduced memory copying between user and kernel space
- **Batch submission**: Multiple operations submitted with a single system call
- **Asynchronous I/O**: Non-blocking operations for better performance
- **Event-driven programming**: Using completion events to handle I/O

## Building Individual Examples

To build a specific example:
```bash
make 01_basic_read
```

## Cleanup

Remove compiled binaries and test files:
```bash
make clean
```

Stop and remove the Docker container:
```bash
docker-compose down
```

## Performance Benefits

io_uring provides significant performance improvements over traditional I/O methods:
- Reduced system call overhead
- Better CPU cache utilization
- Support for batching operations
- True asynchronous I/O without thread pools
- Lower latency for I/O operations

## Additional Resources

- [io_uring introduction](https://kernel.dk/io_uring.pdf)
- [liburing documentation](https://github.com/axboe/liburing)
- [Linux kernel documentation](https://www.kernel.org/doc/html/latest/userspace-api/io_uring.html)

## Notes for macOS Users

These examples require Linux kernel 5.1+ with io_uring support. The provided Docker configuration ensures a compatible environment regardless of your host OS. The container uses Debian 12 (Bookworm) which includes io_uring support by default.
