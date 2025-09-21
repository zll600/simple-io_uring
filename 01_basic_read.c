#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <liburing.h>
#include <sys/stat.h>

#define QUEUE_DEPTH 1

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <file_to_read>\n", argv[0]);
        return 1;
    }

    struct io_uring ring;
    struct io_uring_sqe *sqe;
    struct io_uring_cqe *cqe;

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        return 1;
    }

    off_t file_size = st.st_size;
    if (file_size == 0) {
        printf("File is empty\n");
        close(fd);
        return 0;
    }

    if (io_uring_queue_init(QUEUE_DEPTH, &ring, 0) < 0) {
        perror("io_uring_queue_init");
        close(fd);
        return 1;
    }

    void *buffer = malloc(BLOCK_SIZE);
    if (!buffer) {
        perror("malloc");
        close(fd);
        io_uring_queue_exit(&ring);
        return 1;
    }

    off_t offset = 0;
    int total_read = 0;

    while (offset < file_size) {
        sqe = io_uring_get_sqe(&ring);
        if (!sqe) {
            fprintf(stderr, "Could not get SQE\n");
            break;
        }

        int bytes_to_read = (file_size - offset > BLOCK_SIZE) ? BLOCK_SIZE : (file_size - offset);

        io_uring_prep_read(sqe, fd, buffer, bytes_to_read, offset);

        io_uring_sqe_set_data(sqe, buffer);

        if (io_uring_submit(&ring) < 0) {
            perror("io_uring_submit");
            break;
        }

        if (io_uring_wait_cqe(&ring, &cqe) < 0) {
            perror("io_uring_wait_cqe");
            break;
        }

        if (cqe->res < 0) {
            fprintf(stderr, "Async read failed: %s\n", strerror(-cqe->res));
            io_uring_cqe_seen(&ring, cqe);
            break;
        }

        printf("Read %d bytes from offset %ld:\n", cqe->res, offset);
        fwrite(buffer, 1, cqe->res, stdout);
        printf("\n---\n");

        total_read += cqe->res;
        offset += cqe->res;

        io_uring_cqe_seen(&ring, cqe);

        if (cqe->res < bytes_to_read) {
            break;
        }
    }

    printf("\nTotal bytes read: %d\n", total_read);

    free(buffer);
    close(fd);
    io_uring_queue_exit(&ring);

    return 0;
}