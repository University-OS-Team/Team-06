#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/wait.h>

#include "protocol.h"

#define MAX_LOCAL_SLOTS 128

enum stop_reason { NORMAL, TIMEOUT, CANCEL };

typedef struct {
    int active, pipefd, exited, status;
    pid_t pid;
    char id[32];
    double deadline;
    enum stop_reason reason;
    size_t used;
    char output[MAX_OUTPUT];
} ActiveJob;

static volatile sig_atomic_t stopping;

static void stop_worker(int sig)
{
    (void)sig;
    stopping = 1;
}

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    return ts.tv_sec + ts.tv_nsec / 1000000000.0;
}

static int positive(const char *s, int limit)
{
    char *end;
    errno = 0;

    long n = strtol(s, &end, 10);

    return (!errno && end != s && *end == '\0' &&
            n >= 1 && n <= limit) ? (int)n : -1;
}

static void drain_output(ActiveJob *job)
{
    char buffer[4096];

    for (int i = 0; i < 32 && job->pipefd >= 0; i++) {
        ssize_t n = read(job->pipefd, buffer, sizeof(buffer));

        if (n > 0) {
            size_t space = sizeof(job->output) - job->used;
            size_t copy = (size_t)n < space ? (size_t)n : space;

            memcpy(job->output + job->used, buffer, copy);
            job->used += copy;

        } else if (n == 0) {
            close(job->pipefd);
            job->pipefd = -1;

        } else if (errno != EINTR) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                close(job->pipefd);
                job->pipefd = -1;
            }

            break;
        }
    }
}

static void check_exit(ActiveJob *job)
{
    if (job->exited)
        return;

    pid_t result = waitpid(job->pid, &job->status, WNOHANG);

    if (result == job->pid) {
        job->exited = 1;

    } else if (result < 0 && errno != EINTR) {
        job->exited = 1;
        job->status = 125 << 8;
    }
}

static void stop_job(ActiveJob *job, enum stop_reason reason)
{
    check_exit(job);

    if (job->exited || job->reason != NORMAL)
        return;

    if (kill(-job->pid, SIGKILL) == 0 ||
        kill(job->pid, SIGKILL) == 0)
        job->reason = reason;
}

static int send_packet(int fd, const void *data, size_t len)
{
    if (!stopping)
        return send_all(fd, data, len);

    const char *bytes = data;

    /* Best-effort shutdown reporting: never block indefinitely. */
    while (len > 0) {
        ssize_t n = send(fd, bytes, len,
                         MSG_DONTWAIT | MSG_NOSIGNAL);

        if (n < 0 && errno == EINTR)
            continue;

        if (n <= 0)
            return -1;

        bytes += n;
        len -= (size_t)n;
    }

    return 0;
}

static int send_result(int fd, ActiveJob *job)
{
    char status[64], header[160];

    if (job->reason == CANCEL)
        strcpy(status, "CANCELLED");

    else if (job->reason == TIMEOUT)
        strcpy(status, "KILLED TIMEOUT");

    else if (WIFSIGNALED(job->status))
        snprintf(status, sizeof(status), "KILLED SIGNAL %d",
                 WTERMSIG(job->status));

    else
        snprintf(status, sizeof(status), "DONE %d",
                 WIFEXITED(job->status) ?
                 WEXITSTATUS(job->status) : 125);

    int n = snprintf(header, sizeof(header),
                     "RESULT %s %s %zu\n",
                     job->id, status, job->used);

    if (n < 0 || n >= (int)sizeof(header) ||
        send_packet(fd, header, (size_t)n) != 0)
        return -1;

    if (job->used &&
        send_packet(fd, job->output, job->used) != 0)
        return -1;

    printf("worker: job finished %s %s\n", job->id, status);
    fflush(stdout);

    return 0;
}

static int run_job(int fd, ActiveJob *job, const char *id,
                   int timeout, const char *cmd)
{
    int fds[2];

    memset(job, 0, sizeof(*job));
    strcpy(job->id, id);
    job->pipefd = -1;

    if (pipe2(fds, O_CLOEXEC) != 0)
        goto fail;

    int flags = fcntl(fds[0], F_GETFL);

    if (flags < 0 ||
        fcntl(fds[0], F_SETFL, flags | O_NONBLOCK) < 0) {
        close(fds[0]);
        close(fds[1]);
        goto fail;
    }

    pid_t pid = fork();

    if (pid == 0) {
        if (setpgid(0, 0) < 0)
            _exit(126);

        int input = open("/dev/null", O_RDONLY);

        if (input < 0 ||
            dup2(input, STDIN_FILENO) < 0 ||
            dup2(fds[1], STDOUT_FILENO) < 0 ||
            dup2(fds[1], STDERR_FILENO) < 0)
            _exit(126);

        if (input > 2)
            close(input);

        close(fds[0]);

        if (fds[1] > 2)
            close(fds[1]);

        close(fd);

        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);

        _exit(127);
    }

    close(fds[1]);

    if (pid < 0) {
        close(fds[0]);
        goto fail;
    }

    setpgid(pid, pid);

    job->active = 1;
    job->pid = pid;
    job->pipefd = fds[0];
    job->deadline = now_seconds() + timeout;

    printf("worker: job started %s\n", id);
    fflush(stdout);

    return 0;

fail:
    job->status = 125 << 8;

    return send_result(fd, job);
}

static int handle_message(int fd, ActiveJob *jobs,
                          int k, char *line)
{
    if (strncmp(line, "CANCEL ", 7) == 0) {
        for (int i = 0; i < k; i++) {
            if (jobs[i].active &&
                strcmp(jobs[i].id, line + 7) == 0)
                stop_job(&jobs[i], CANCEL);
        }

        return 0;
    }

    if (strncmp(line, "JOB ", 4) != 0)
        return -1;

    char *id = line + 4;
    char *timeout_text = strchr(id, ' ');

    if (!timeout_text)
        return -1;

    *timeout_text++ = '\0';

    char *cmd = strchr(timeout_text, ' ');

    if (!cmd)
        return -1;

    *cmd++ = '\0';

    int timeout = positive(timeout_text, INT_MAX);

    if (!*id ||
        strlen(id) >= sizeof(jobs[0].id) ||
        timeout < 0 ||
        !*cmd ||
        strlen(cmd) > MAX_CMD)
        return -1;

    ActiveJob *slot = NULL;

    for (int i = 0; i < k; i++) {
        if (jobs[i].active &&
            strcmp(jobs[i].id, id) == 0)
            return -1;

        if (!jobs[i].active && !slot)
            slot = &jobs[i];
    }

    return slot ?
        run_job(fd, slot, id, timeout, cmd) : -1;
}

static int connect_server(const char *host, const char *port)
{
    struct addrinfo hints = {0}, *addresses;

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(host, port, &hints, &addresses) != 0)
        return -1;

    int fd = -1;

    for (struct addrinfo *a = addresses; a; a = a->ai_next) {
        fd = socket(a->ai_family,
                    a->ai_socktype,
                    a->ai_protocol);

        if (fd < 0)
            continue;

        if (connect(fd, a->ai_addr, a->ai_addrlen) == 0)
            break;

        close(fd);
        fd = -1;
    }

    freeaddrinfo(addresses);

    return fd;
}

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "Usage: %s <host> <port> [K]\n",
                argv[0]);
        return 1;
    }

    int k = argc == 4 ?
        positive(argv[3], MAX_LOCAL_SLOTS) : 1;

    if (k < 0 || positive(argv[2], 65535) < 0)
        return 1;

    struct sigaction action = {0};

    action.sa_handler = stop_worker;

    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGINT, &action, NULL);

    signal(SIGPIPE, SIG_IGN);

    ActiveJob *jobs = calloc((size_t)k, sizeof(*jobs));

    if (!jobs)
        return 1;

    int fd = connect_server(argv[1], argv[2]);

    if (fd < 0) {
        free(jobs);
        return 1;
    }

    printf("worker: connected to %s:%s, K=%d\n",
           argv[1], argv[2], k);

    fflush(stdout);

    char hello[64];

    int n = snprintf(hello, sizeof(hello), "HELLO %d\n", k);

    int failed = send_all(fd, hello, (size_t)n) != 0;

    while (!stopping && !failed) {
        struct pollfd ready = {
            .fd = fd,
            .events = POLLIN
        };

        int rc = poll(&ready, 1, 20);

        if (rc < 0 && errno != EINTR)
            break;

        if (rc > 0) {
            if (!(ready.revents & POLLIN))
                break;

            char line[MAX_LINE];

            if (recv_line(fd, line, sizeof(line)) != 1 ||
                handle_message(fd, jobs, k, line) != 0)
                break;
        }

        for (int i = 0; i < k; i++) {
            ActiveJob *job = &jobs[i];

            if (!job->active)
                continue;

            drain_output(job);
            check_exit(job);

            if (!job->exited &&
                now_seconds() >= job->deadline)
                stop_job(job, TIMEOUT);

            if (job->exited) {
                drain_output(job);

                if (job->pipefd >= 0)
                    close(job->pipefd);

                job->pipefd = -1;
                job->active = 0;

                if (send_result(fd, job) != 0) {
                    failed = 1;
                    break;
                }
            }
        }
    }

    int report = stopping && !failed;

    /* Kill all remaining children before waiting for any of them. */
    for (int i = 0; i < k; i++) {
        ActiveJob *job = &jobs[i];

        if (!job->active)
            continue;

        check_exit(job);

        if (!job->exited) {
            kill(-job->pid, SIGKILL);
            kill(job->pid, SIGKILL);
        }
    }

    /* Reap, collect remaining output, and report the actual status. */
    for (int i = 0; i < k; i++) {
        ActiveJob *job = &jobs[i];

        if (!job->active)
            continue;

        if (!job->exited) {
            pid_t rc;

            do {
                rc = waitpid(job->pid, &job->status, 0);
            } while (rc < 0 && errno == EINTR);

            if (rc < 0)
                job->status = 125 << 8;
        }

        drain_output(job);

        if (job->pipefd >= 0)
            close(job->pipefd);

        if (report && send_result(fd, job) != 0)
            report = 0;

        job->active = 0;
    }

    close(fd);
    free(jobs);

    return failed ? 1 : 0;
}
