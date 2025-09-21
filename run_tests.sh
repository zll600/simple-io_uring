#!/bin/bash

echo "==================================="
echo "Running io_uring Examples Tests"
echo "==================================="

echo "Creating test data file..."
echo "This is a test file for io_uring examples.
It contains multiple lines of text.
Line 3: Hello io_uring!
Line 4: Testing async I/O operations.
Line 5: Linux kernel async I/O interface." > test_data.txt

echo ""
echo "Test 1: Basic Read"
echo "-------------------"
./01_basic_read test_data.txt

echo ""
echo "Test 2: Basic Write"
echo "-------------------"
./02_basic_write output.txt "Hello from io_uring write test!"
echo "Contents of output.txt:"
cat output.txt

echo ""
echo "Test 3: Batch Operations"
echo "-------------------------"
./03_batch_operations
echo "Created files:"
ls -la test_file_*.txt | head -5

echo ""
echo "Test 4: File Copy"
echo "------------------"
dd if=/dev/urandom of=large_test.bin bs=1M count=10 2>/dev/null
./04_file_copy large_test.bin copied_file.bin
echo "Verifying copy..."
if cmp -s large_test.bin copied_file.bin; then
    echo "File copy successful - files are identical"
else
    echo "File copy failed - files differ"
fi

echo ""
echo "Test 5: Echo Server"
echo "--------------------"
echo "Starting echo server in background..."
./05_echo_server &
SERVER_PID=$!
sleep 2

echo "Testing echo server with netcat..."
echo "Hello io_uring server!" | nc -w 1 localhost 8080

kill $SERVER_PID 2>/dev/null
echo "Echo server stopped"

echo ""
echo "Cleaning up test files..."
rm -f test_data.txt output.txt test_file_*.txt large_test.bin copied_file.bin

echo ""
echo "==================================="
echo "All tests completed!"
echo "==================================="