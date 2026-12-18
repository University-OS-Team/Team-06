/* Answers the four client requests. It only talks to the job manager through
 * the functions in job_api.h: no job->state = ... here, no table_lock here. */
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "client_handler.h"
#include "job_api.h"
#include "protocol.h"

/* send one answer line (adds the newline) */
static void reply(int fd, const char *fmt, ...)
{
    char line[MAX_LINE + 32];
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(line, sizeof line - 1, fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    if ((size_t)n > sizeof line - 2)
        n = sizeof line - 2;
    line[n++] = '\n';
    send_all(fd, line, (size_t)n);      /* if the client is gone, nothing to do */
}

/* does line start with the word verb? if yes, rest = what comes after it */
static int is_verb(const char *line, const char *verb, const char **rest)
{
    size_t n = strlen(verb);

    if (strncmp(line, verb, n) != 0)
        return 0;
    if (line[n] == '\0') {
        *rest = line + n;
        return 1;
    }
    if (line[n] == ' ') {
        *rest = line + n + 1;
        return 1;
    }
    return 0;
}

/* SUBMIT <timeout> <priority> <command...>: the command is the last field */
static void do_submit(int fd, const char *rest)
{
    char id[64];
    char *end;
    long timeout, prio;
    const char *cmd;

    errno = 0;
    timeout = strtol(rest, &end, 10);
    if (errno != 0 || end == rest || *end != ' ') {
        reply(fd, "ERR bad request: SUBMIT <timeout> <priority> <command>");
        return;
    }
    rest = end + 1;
    prio = strtol(rest, &end, 10);
    if (errno != 0 || end == rest || *end != ' ') {
        reply(fd, "ERR bad request: SUBMIT <timeout> <priority> <command>");
        return;
    }
    cmd = end + 1;

    if (timeout < 1 || timeout > INT_MAX) {
        reply(fd, "ERR timeout must be at least 1");
        return;
    }
    if (prio < 0 || prio > 9) {
        reply(fd, "ERR priority must be from 0 to 9");
        return;
    }
    if (*cmd == '\0') {
        reply(fd, "ERR empty command");
        return;
    }
    if (strlen(cmd) > MAX_CMD) {
        reply(fd, "ERR command too long");
        return;
    }

    /* the id is answered only AFTER the job manager says it is saved */
    if (submit_job(cmd, (int)timeout, (int)prio, id, sizeof id) != 0) {
        reply(fd, "ERR the server could not save the job");
        return;
    }
    printf("server: job accepted %s\n", id);
    fflush(stdout);

    scheduler_dispatch();               /* a worker may be free: start it now */
    reply(fd, "OK %s", id);
}

static void do_status(int fd, const char *id)
{
    char line[MAX_LINE];

    if (job_status(id, line, sizeof line) == 0)
        reply(fd, "%s", line);          /* the job manager's own status text */
    else
        reply(fd, "%s UNKNOWN", id);    /* id echoed exactly as given */
}

static void do_cancel(int fd, const char *id)
{
    int r = job_cancel(id);

    if (r == 0)
        reply(fd, "%s CANCELLED", id);
    else if (r == 1)
        reply(fd, "%s ALREADY FINISHED", id);
    else if (r == -2)
        reply(fd, "ERR cancellation could not be confirmed");
    else
        reply(fd, "%s UNKNOWN", id);
}

static void do_fetch(int fd, const char *id)
{
    char *data = NULL;
    size_t len = 0;
    int r = job_output(id, &data, &len);

    if (r == 0) {
        char head[64];
        int n = snprintf(head, sizeof head, "DATA %zu\n", len);   /* length prefix */
        send_all(fd, head, (size_t)n);
        if (len > 0)
            send_all(fd, data, len);                              /* exactly len bytes */
        free(data);
    } else if (r == 1) {
        reply(fd, "%s NOT FINISHED", id);
    } else {
        reply(fd, "%s UNKNOWN", id);
    }
}

void handle_client(int fd, const char *first_line)
{
    const char *rest;

    if (is_verb(first_line, "SUBMIT", &rest))
        do_submit(fd, rest);
    else if (is_verb(first_line, "STATUS", &rest) && *rest != '\0')
        do_status(fd, rest);
    else if (is_verb(first_line, "CANCEL", &rest) && *rest != '\0')
        do_cancel(fd, rest);
    else if (is_verb(first_line, "FETCH", &rest) && *rest != '\0')
        do_fetch(fd, rest);
    else
        reply(fd, "ERR bad request");
}
