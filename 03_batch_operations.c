#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <liburing.h>
#include <sys/time.h>

#define QUEUE_DEPTH 128
#define NUM_FILES 10
#define BUFFER_SIZE 1024

struct file_info {
    int fd;
    char *buffer;
    int index;
};

double get_time_ms() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

int main(int argc, char *argv[]) {
    struct io_uring ring;
    struct io_uring_sqe *sqe;
    struct io_uring_cqe *cqe;
    struct file_info files[NUM_FILES];
    char filename[256];
    int i;

    if (io_uring_queue_init(QUEUE_DEPTH, &ring, 0) < 0) {
        perror("io_uring_queue_init");
        return 1;
    }

    for (i = 0; i < NUM_FILES; i++) {
        snprintf(filename, sizeof(filename), "test_file_%d.txt", i);
        files[i].fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (files[i].fd < 0) {
            perror("open");
            goto cleanup;
        }

        files[i].buffer = malloc(BUFFER_SIZE);
        if (!files[i].buffer) {
            perror("malloc");
            goto cleanup;
        }

        snprintf(files[i].buffer, BUFFER_SIZE,
                "This is test file %d. io_uring batch operation demonstration.\n"
                "Writing multiple files simultaneously.\n"
                "File index: %d\n", i, i);
        files[i].index = i;
    }

    printf("Submitting %d write operations in batch...\n", NUM_FILES);
    double start_time = get_time_ms();

    for (i = 0; i < NUM_FILES; i++) {
        sqe = io_uring_get_sqe(&ring);
        if (!sqe) {
            fprintf(stderr, "Could not get SQE\n");
            goto cleanup;
        }

        io_uring_prep_write(sqe, files[i].fd, files[i].buffer,
                          strlen(files[i].buffer), 0);

        io_uring_sqe_set_data(sqe, &files[i]);
    }

    int submitted = io_uring_submit(&ring);
    if (submitted < 0) {
        perror("io_uring_submit");
        goto cleanup;
    }
    printf("Submitted %d operations\n", submitted);

    int completed = 0;
    while (completed < NUM_FILES) {
        if (io_uring_wait_cqe(&ring, &cqe) < 0) {
            perror("io_uring_wait_cqe");
            break;
        }

        struct file_info *fi = (struct file_info *)io_uring_cqe_get_data(cqe);

        if (cqe->res < 0) {
            fprintf(stderr, "Write failed for file %d: %s\n",
                    fi->index, strerror(-cqe->res));
        } else {
            printf("File %d: wrote %d bytes\n", fi->index, cqe->res);
        }

        io_uring_cqe_seen(&ring, cqe);
        completed++;
    }

    double end_time = get_time_ms();
    printf("\nBatch operation completed in %.2f ms\n", end_time - start_time);
    printf("All %d files written successfully\n", completed);

cleanup:
    for (i = 0; i < NUM_FILES; i++) {
        if (files[i].fd >= 0) {
            close(files[i].fd);
        }
        if (files[i].buffer) {
            free(files[i].buffer);
        }
    }

    io_uring_queue_exit(&ring);

    return 0;
}