#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <poll.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "protocol.h"
#include "client_handler.h"
#include "scheduler.h"
#include "policy.h"
#include "job_manager.h"


static volatile sig_atomic_t stopping = 0;
static volatile sig_atomic_t requested_policy = -1;

#define MAX_CONNECTIONS 1024

static int connections[MAX_CONNECTIONS];
static int active_connections = 0;

static pthread_mutex_t connections_lock =
    PTHREAD_MUTEX_INITIALIZER;

static pthread_cond_t connections_done =
    PTHREAD_COND_INITIALIZER;

static int track_connection(int fd)
{
    pthread_mutex_lock(&connections_lock);

    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (connections[i] == -1) {
            connections[i] = fd;
            active_connections++;

            pthread_mutex_unlock(&connections_lock);
            return 0;
        }
    }

    pthread_mutex_unlock(&connections_lock);
    return -1;
}

static void close_connection(int fd)
{
    pthread_mutex_lock(&connections_lock);

    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (connections[i] == fd) {
            connections[i] = -1;
            close(fd);
            active_connections--;

            pthread_cond_broadcast(&connections_done);
            break;
        }
    }

    pthread_mutex_unlock(&connections_lock);
}

static void drain_connections(void)
{
    pthread_mutex_lock(&connections_lock);

    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (connections[i] >= 0)
            shutdown(connections[i], SHUT_RDWR);
    }

    while (active_connections > 0)
        pthread_cond_wait(&connections_done,
                          &connections_lock);

    pthread_mutex_unlock(&connections_lock);
}

static void handle_sigterm(int sig)
{
    (void)sig;
    stopping = 1;
}

static void handle_policy_signal(int sig)
{
    requested_policy = (sig == SIGUSR1)
        ? POLICY_FIFO
        : POLICY_PRIORITY_AGING;
}

static void apply_policy_request(void)
{
    sigset_t mask, previous;

    sigemptyset(&mask);
    sigaddset(&mask, SIGUSR1);
    sigaddset(&mask, SIGUSR2);

    if (pthread_sigmask(SIG_BLOCK, &mask, &previous) != 0)
        return;

    sig_atomic_t mode = requested_policy;
    requested_policy = -1;

    pthread_sigmask(SIG_SETMASK, &previous, NULL);

    if (mode == -1)
        return;

    pthread_mutex_lock(&table_lock);
    policy_set((SchedulingPolicy)mode);
    pthread_mutex_unlock(&table_lock);

    printf("sched: policy switched to %s\n",
           mode == POLICY_FIFO
               ? "FIFO"
               : "PRIORITY_AGING");
    fflush(stdout);
}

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
        WorkerResult result = {0};
        char *output = NULL;

        if (receive_worker_result(fd, message,
                                  &result, &output) != 0) {
            fprintf(stderr, "server: invalid worker result\n");
            free(output);
            break;
        }

        int completed = scheduler_finish_job_with_output(
            worker_id, &result, output);

        free(output);

        if (completed != 0) {
            fprintf(stderr, "server: job completion rejected\n");
            break;
        }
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

    close_connection(fd);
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

    for (int i = 0; i < MAX_CONNECTIONS; i++)
        connections[i] = -1;

    struct sigaction action = {0};
    action.sa_handler = handle_sigterm;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGTERM, &action, NULL) < 0) {
        perror("sigaction");
        return 1;
    }

    struct sigaction policy_action = {0};
    policy_action.sa_handler = handle_policy_signal;
    sigemptyset(&policy_action.sa_mask);
    sigaddset(&policy_action.sa_mask, SIGUSR1);
    sigaddset(&policy_action.sa_mask, SIGUSR2);

    if (sigaction(SIGUSR1, &policy_action, NULL) < 0 ||
        sigaction(SIGUSR2, &policy_action, NULL) < 0) {
        perror("sigaction policy");
        return 1;
    }

    sigset_t term_mask;
    sigemptyset(&term_mask);
    sigaddset(&term_mask, SIGTERM);
    sigaddset(&term_mask, SIGUSR1);
    sigaddset(&term_mask, SIGUSR2);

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

    int flags = fcntl(listener, F_GETFL);

    if (flags < 0 ||
        fcntl(listener, F_SETFL, flags | O_NONBLOCK) < 0) {
        perror("fcntl");
        close(listener);
        return 1;
    }

    if (job_manager_init() != 0) {
        fprintf(stderr, "server: job manager initialization failed\n");
        close(listener);
        return 1;
    }

    printf("server: listening on port %ld\n", port);
    fflush(stdout);

    while (!stopping) {
        apply_policy_request();
        struct pollfd ready = {
            .fd = listener,
            .events = POLLIN
        };

        int rc = poll(&ready, 1, 100);

        if (stopping)
            break;

        if (rc < 0) {
            if (errno == EINTR)
                continue;

            perror("poll");
            break;
        }

        if (rc == 0)
            continue;

        int fd = accept(listener, NULL, NULL);

        if (fd < 0) {
            if (errno == EINTR ||
                errno == EAGAIN ||
                errno == EWOULDBLOCK)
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

        if (stopping || track_connection(fd) != 0) {
            free(arg);
            close(fd);
            continue;
        }

        pthread_t thread;

        if (pthread_sigmask(SIG_BLOCK, &term_mask, NULL) != 0) {
            free(arg);
            close_connection(fd);
            continue;
        }

        int created = pthread_create(&thread, NULL,
                                     connection_thread, arg);

        pthread_sigmask(SIG_UNBLOCK, &term_mask, NULL);

        if (created != 0) {
            free(arg);
            close_connection(fd);
            continue;
        }

        pthread_detach(thread);
    }

    close(listener);

    if (stopping) {
        printf("server: shutting down on SIGTERM\n");
        fflush(stdout);
    }

    drain_connections();
    job_manager_shutdown();

    return stopping ? 0 : 1;
}
