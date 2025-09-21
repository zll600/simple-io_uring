#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <liburing.h>

#define QUEUE_DEPTH 1

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <file_to_write> <text_to_write>\n", argv[0]);
        return 1;
    }

    struct io_uring ring;
    struct io_uring_sqe *sqe;
    struct io_uring_cqe *cqe;

    int fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    if (io_uring_queue_init(QUEUE_DEPTH, &ring, 0) < 0) {
        perror("io_uring_queue_init");
        close(fd);
        return 1;
    }

    char *text = argv[2];
    size_t text_len = strlen(text);

    char *buffer = malloc(text_len + 1);
    if (!buffer) {
        perror("malloc");
        close(fd);
        io_uring_queue_exit(&ring);
        return 1;
    }
    strcpy(buffer, text);
    buffer[text_len] = '\n';

    sqe = io_uring_get_sqe(&ring);
    if (!sqe) {
        fprintf(stderr, "Could not get SQE\n");
        free(buffer);
        close(fd);
        io_uring_queue_exit(&ring);
        return 1;
    }

    io_uring_prep_write(sqe, fd, buffer, text_len + 1, 0);

    io_uring_sqe_set_data(sqe, buffer);

    if (io_uring_submit(&ring) < 0) {
        perror("io_uring_submit");
        free(buffer);
        close(fd);
        io_uring_queue_exit(&ring);
        return 1;
    }

    if (io_uring_wait_cqe(&ring, &cqe) < 0) {
        perror("io_uring_wait_cqe");
        free(buffer);
        close(fd);
        io_uring_queue_exit(&ring);
        return 1;
    }

    if (cqe->res < 0) {
        fprintf(stderr, "Async write failed: %s\n", strerror(-cqe->res));
    } else {
        printf("Successfully wrote %d bytes to %s\n", cqe->res, argv[1]);
    }

    io_uring_cqe_seen(&ring, cqe);

    free(buffer);
    close(fd);
    io_uring_queue_exit(&ring);

    return 0;
}