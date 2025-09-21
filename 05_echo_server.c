#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <liburing.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8080
#define QUEUE_DEPTH 256
#define BUFFER_SIZE 1024
#define MAX_CONNECTIONS 128

enum {
    EVENT_TYPE_ACCEPT,
    EVENT_TYPE_READ,
    EVENT_TYPE_WRITE
};

struct conn_info {
    int fd;
    int type;
    char buffer[BUFFER_SIZE];
    int buffer_len;
};

int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

int setup_listening_socket(int port) {
    int server_fd;
    struct sockaddr_in address;
    int opt = 1;

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket");
        return -1;
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT,
                   &opt, sizeof(opt))) {
        perror("setsockopt");
        close(server_fd);
        return -1;
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, MAX_CONNECTIONS) < 0) {
        perror("listen");
        close(server_fd);
        return -1;
    }

    return server_fd;
}

void add_accept(struct io_uring *ring, int server_fd, struct sockaddr_in *client_addr, socklen_t *client_len) {
    struct io_uring_sqe *sqe = io_uring_get_sqe(ring);
    struct conn_info *conn = malloc(sizeof(*conn));

    conn->fd = server_fd;
    conn->type = EVENT_TYPE_ACCEPT;

    io_uring_prep_accept(sqe, server_fd, (struct sockaddr *)client_addr, client_len, 0);
    io_uring_sqe_set_data(sqe, conn);
}

void add_read(struct io_uring *ring, int client_fd) {
    struct io_uring_sqe *sqe = io_uring_get_sqe(ring);
    struct conn_info *conn = malloc(sizeof(*conn));

    conn->fd = client_fd;
    conn->type = EVENT_TYPE_READ;
    memset(conn->buffer, 0, BUFFER_SIZE);

    io_uring_prep_recv(sqe, client_fd, conn->buffer, BUFFER_SIZE, 0);
    io_uring_sqe_set_data(sqe, conn);
}

void add_write(struct io_uring *ring, int client_fd, char *buffer, int len) {
    struct io_uring_sqe *sqe = io_uring_get_sqe(ring);
    struct conn_info *conn = malloc(sizeof(*conn));

    conn->fd = client_fd;
    conn->type = EVENT_TYPE_WRITE;
    memcpy(conn->buffer, buffer, len);
    conn->buffer_len = len;

    io_uring_prep_send(sqe, client_fd, conn->buffer, len, 0);
    io_uring_sqe_set_data(sqe, conn);
}

int main() {
    struct io_uring ring;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);

    int server_fd = setup_listening_socket(PORT);
    if (server_fd < 0) {
        fprintf(stderr, "Failed to setup listening socket\n");
        return 1;
    }

    printf("Echo server listening on port %d\n", PORT);
    printf("Use 'telnet localhost %d' to connect\n", PORT);

    if (io_uring_queue_init(QUEUE_DEPTH, &ring, 0) < 0) {
        perror("io_uring_queue_init");
        close(server_fd);
        return 1;
    }

    add_accept(&ring, server_fd, &client_addr, &client_len);
    io_uring_submit(&ring);

    while (1) {
        struct io_uring_cqe *cqe;

        if (io_uring_wait_cqe(&ring, &cqe) < 0) {
            perror("io_uring_wait_cqe");
            break;
        }

        struct conn_info *conn = (struct conn_info *)io_uring_cqe_get_data(cqe);

        if (cqe->res < 0) {
            if (conn->type == EVENT_TYPE_ACCEPT) {
                fprintf(stderr, "Accept failed: %s\n", strerror(-cqe->res));
                add_accept(&ring, server_fd, &client_addr, &client_len);
            } else {
                close(conn->fd);
            }
        } else {
            switch (conn->type) {
                case EVENT_TYPE_ACCEPT:
                    {
                        int client_fd = cqe->res;
                        printf("New connection accepted (fd=%d)\n", client_fd);

                        add_accept(&ring, server_fd, &client_addr, &client_len);

                        add_read(&ring, client_fd);
                    }
                    break;

                case EVENT_TYPE_READ:
                    if (cqe->res == 0) {
                        printf("Client disconnected (fd=%d)\n", conn->fd);
                        close(conn->fd);
                    } else {
                        printf("Received %d bytes from client (fd=%d)\n", cqe->res, conn->fd);

                        add_write(&ring, conn->fd, conn->buffer, cqe->res);

                        add_read(&ring, conn->fd);
                    }
                    break;

                case EVENT_TYPE_WRITE:
                    printf("Sent %d bytes to client (fd=%d)\n", cqe->res, conn->fd);
                    break;
            }
        }

        free(conn);
        io_uring_cqe_seen(&ring, cqe);
        io_uring_submit(&ring);
    }

    close(server_fd);
    io_uring_queue_exit(&ring);

    return 0;
}