#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <liburing.h>
#include <sys/stat.h>
#include <sys/time.h>

#define QUEUE_DEPTH 64

struct io_data {
    int read_fd;
    int write_fd;
    off_t offset;
    void *buffer;
};

double get_time_ms() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

int copy_file_traditional(const char *src, const char *dst) {
    int src_fd = open(src, O_RDONLY);
    if (src_fd < 0) return -1;

    int dst_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (dst_fd < 0) {
        close(src_fd);
        return -1;
    }

    char buffer[BLOCK_SIZE];
    ssize_t bytes_read, bytes_written;
    int total_bytes = 0;

    double start_time = get_time_ms();

    while ((bytes_read = read(src_fd, buffer, sizeof(buffer))) > 0) {
        bytes_written = write(dst_fd, buffer, bytes_read);
        if (bytes_written != bytes_read) {
            close(src_fd);
            close(dst_fd);
            return -1;
        }
        total_bytes += bytes_written;
    }

    double end_time = get_time_ms();
    printf("Traditional copy: %d bytes in %.2f ms\n", total_bytes, end_time - start_time);

    close(src_fd);
    close(dst_fd);
    return total_bytes;
}

int copy_file_io_uring(const char *src, const char *dst) {
    struct io_uring ring;
    struct io_uring_sqe *sqe;
    struct io_uring_cqe *cqe;
    struct io_data *data;

    int src_fd = open(src, O_RDONLY);
    if (src_fd < 0) {
        perror("open source");
        return -1;
    }

    int dst_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (dst_fd < 0) {
        perror("open destination");
        close(src_fd);
        return -1;
    }

    struct stat st;
    if (fstat(src_fd, &st) < 0) {
        perror("fstat");
        close(src_fd);
        close(dst_fd);
        return -1;
    }

    if (io_uring_queue_init(QUEUE_DEPTH, &ring, 0) < 0) {
        perror("io_uring_queue_init");
        close(src_fd);
        close(dst_fd);
        return -1;
    }

    off_t file_size = st.st_size;
    int total_bytes = 0;
    int pending_reads = 0;
    int pending_writes = 0;
    off_t read_offset = 0;

    double start_time = get_time_ms();

    while (read_offset < file_size || pending_reads > 0 || pending_writes > 0) {
        while (read_offset < file_size && pending_reads < QUEUE_DEPTH/2) {
            sqe = io_uring_get_sqe(&ring);
            if (!sqe) break;

            data = malloc(sizeof(*data));
            data->buffer = malloc(BLOCK_SIZE);
            data->read_fd = src_fd;
            data->write_fd = dst_fd;
            data->offset = read_offset;

            int bytes_to_read = (file_size - read_offset > BLOCK_SIZE) ?
                               BLOCK_SIZE : (file_size - read_offset);

            io_uring_prep_read(sqe, src_fd, data->buffer, bytes_to_read, read_offset);
            io_uring_sqe_set_data(sqe, data);
            sqe->flags |= IOSQE_IO_LINK;

            read_offset += bytes_to_read;
            pending_reads++;
        }

        int submitted = io_uring_submit(&ring);
        if (submitted < 0) {
            perror("io_uring_submit");
            break;
        }

        while (pending_reads > 0 || pending_writes > 0) {
            if (io_uring_peek_cqe(&ring, &cqe) < 0) {
                break;
            }
            if (!cqe) break;

            data = (struct io_data *)io_uring_cqe_get_data(cqe);

            if (cqe->res < 0) {
                fprintf(stderr, "Operation failed: %s\n", strerror(-cqe->res));
                io_uring_cqe_seen(&ring, cqe);
                break;
            }

            if (data->read_fd == src_fd && pending_reads > 0) {
                pending_reads--;

                sqe = io_uring_get_sqe(&ring);
                if (sqe) {
                    io_uring_prep_write(sqe, dst_fd, data->buffer, cqe->res, data->offset);
                    io_uring_sqe_set_data(sqe, data);
                    pending_writes++;
                    io_uring_submit(&ring);
                }
            } else if (pending_writes > 0) {
                pending_writes--;
                total_bytes += cqe->res;
                free(data->buffer);
                free(data);
            }

            io_uring_cqe_seen(&ring, cqe);
        }
    }

    double end_time = get_time_ms();
    printf("io_uring copy: %d bytes in %.2f ms\n", total_bytes, end_time - start_time);

    close(src_fd);
    close(dst_fd);
    io_uring_queue_exit(&ring);

    return total_bytes;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <source_file> <destination_file>\n", argv[0]);
        return 1;
    }

    printf("Copying %s to %s\n\n", argv[1], argv[2]);

    printf("Using traditional read/write:\n");
    if (copy_file_traditional(argv[1], "copy_traditional.tmp") < 0) {
        fprintf(stderr, "Traditional copy failed\n");
    }

    printf("\nUsing io_uring:\n");
    if (copy_file_io_uring(argv[1], argv[2]) < 0) {
        fprintf(stderr, "io_uring copy failed\n");
        return 1;
    }

    unlink("copy_traditional.tmp");

    return 0;
}