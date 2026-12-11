#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>
#include <pthread.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "protocol.h"
#include "client_handler.h"
#include "scheduler.h"


static void handle_worker(int fd, const char *line)
{
    char *end;
    errno = 0;

    long k = strtol(line + 6, &end, 10);

    if (errno || end == line + 6 || *end != '\0' ||
        k < 1 || k > INT_MAX) {
        fprintf(stderr, "server: invalid worker HELLO\n");
        return;
    }

    int worker_id = scheduler_add_worker(fd, (int)k);

    if (worker_id < 0) {
        fprintf(stderr, "server: worker registration failed\n");
        return;
    }

    fflush(stdout);

    scheduler_dispatch();

    char message[MAX_LINE];

    while (recv_line(fd, message, sizeof(message)) == 1) {
        /*
         * RESULT processing will be integrated next.
         * Until then, disconnect rather than lose job output.
         */
        fprintf(stderr,
                "server: worker message not supported yet\n");
        break;
    }

    shutdown(fd, SHUT_RDWR);

    printf("server: worker %d disconnected\n", worker_id);
    fflush(stdout);

    if (scheduler_worker_disconnected(worker_id) != 0) {
        fprintf(stderr, "server: worker recovery failed\n");
    }
}

static void *connection_thread(void *arg)
{
    int fd = *(int *)arg;
    free(arg);

    char line[MAX_LINE];

    if (recv_line(fd, line, sizeof(line)) == 1) {
        if (strncmp(line, "HELLO ", 6) == 0) {
            handle_worker(fd, line);
        } else {
            printf("server: client connected\n");
            fflush(stdout);
            handle_client(fd, line);
        }
    }

    close(fd);
    return NULL;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        return 1;
    }

    char *end;
    errno = 0;
    long port = strtol(argv[1], &end, 10);

    if (errno || end == argv[1] || *end != '\0' ||
        port < 1 || port > 65535) {
        fprintf(stderr, "Invalid port\n");
        return 1;
    }

    int listener = socket(AF_INET, SOCK_STREAM, 0);

    if (listener < 0) {
        perror("socket");
        return 1;
    }

    int reuse = 1;

    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof(reuse)) < 0) {
        perror("setsockopt");
        close(listener);
        return 1;
    }

    struct sockaddr_in address = {0};

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons((unsigned short)port);

    if (bind(listener, (struct sockaddr *)&address,
             sizeof(address)) < 0) {
        perror("bind");
        close(listener);
        return 1;
    }

    if (listen(listener, 128) < 0) {
        perror("listen");
        close(listener);
        return 1;
    }

    printf("server: listening on port %ld\n", port);
    fflush(stdout);

    while (1) {
        int fd = accept(listener, NULL, NULL);

        if (fd < 0) {
            if (errno == EINTR)
                continue;

            perror("accept");
            break;
        }

        int *arg = malloc(sizeof(*arg));

        if (arg == NULL) {
            close(fd);
            continue;
        }

        *arg = fd;

        pthread_t thread;

        if (pthread_create(&thread, NULL,
                           connection_thread, arg) != 0) {
            free(arg);
            close(fd);
            continue;
        }

        pthread_detach(thread);
    }

    close(listener);
    return 1;
}
