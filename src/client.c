/* client: ./client <host> <port> submit "<cmd>" <timeout> [priority]
 *                                status <id> | cancel <id> | fetch <id>
 * One request, one answer, exit.
 * Exit codes: 0 ok, 1 refused / not finished / already finished / error,
 *             2 unknown id, 3 cannot connect. */
#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "protocol.h"

#define EXIT_FAIL    1
#define EXIT_UNKNOWN 2
#define EXIT_NOCONN  3

static void usage(void)
{
    fprintf(stderr,
            "usage: client <host> <port> submit \"<cmd>\" <timeout> [priority]\n"
            "       client <host> <port> status <id>\n"
            "       client <host> <port> cancel <id>\n"
            "       client <host> <port> fetch <id>\n");
    exit(EXIT_FAIL);
}

static int connect_to(const char *host, const char *port)
{
    struct addrinfo hints, *res, *ai;
    int fd = -1;

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, port, &hints, &res) != 0)
        return -1;
    for (ai = res; ai != NULL; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0)
            continue;
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0)
            break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    return fd;
}

/* parse a whole-string integer; returns 0 on success */
static int parse_int(const char *s, long *out)
{
    char *end;
    errno = 0;
    *out = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0')
        return -1;
    return 0;
}

/* an id must be one word, or it would break the line format */
static int id_is_one_word(const char *id)
{
    if (*id == '\0')
        return 0;
    for (; *id; id++)
        if (isspace((unsigned char)*id))
            return 0;
    return 1;
}

/* does string s end with suffix? */
static int ends_with(const char *s, const char *suffix)
{
    size_t ls = strlen(s), lx = strlen(suffix);
    return ls >= lx && strcmp(s + ls - lx, suffix) == 0;
}

static void send_request(int fd, const char *line)
{
    if (send_all(fd, line, strlen(line)) != 0) {
        fprintf(stderr, "client: cannot send request\n");
        exit(EXIT_FAIL);
    }
}

static void read_answer(int fd, char *line, size_t max)
{
    if (recv_line(fd, line, max) != 1) {
        fprintf(stderr, "client: no answer from server\n");
        exit(EXIT_FAIL);
    }
}

/* Answers that start with ERR end the program with a non-zero exit. */
static void check_err(const char *line)
{
    if (strncmp(line, "ERR", 3) == 0 && (line[3] == ' ' || line[3] == '\0')) {
        fprintf(stderr, "%s\n", line);
        exit(EXIT_FAIL);
    }
}

static void do_submit(int fd, int argc, char **argv)
{
    char req[MAX_LINE], ans[MAX_LINE];
    long timeout, prio = 0;
    int n;

    if (argc < 2 || argc > 3)
        usage();
    if (parse_int(argv[1], &timeout) != 0 ||
        (argc == 3 && parse_int(argv[2], &prio) != 0)) {
        fprintf(stderr, "ERR timeout and priority must be numbers\n");
        exit(EXIT_FAIL);
    }
    if (strchr(argv[0], '\n') != NULL) {
        fprintf(stderr, "ERR command must be on one line\n");
        exit(EXIT_FAIL);
    }
    if (strlen(argv[0]) > MAX_CMD) {
        fprintf(stderr, "ERR command too long\n");
        exit(EXIT_FAIL);
    }
    /* command is the last field, so it may contain spaces */
    n = snprintf(req, sizeof req, "SUBMIT %ld %ld %s\n", timeout, prio, argv[0]);
    if (n < 0 || (size_t)n >= sizeof req) {
        fprintf(stderr, "ERR command too long\n");
        exit(EXIT_FAIL);
    }
    send_request(fd, req);
    read_answer(fd, ans, sizeof ans);
    check_err(ans);
    if (strncmp(ans, "OK ", 3) == 0 && ans[3] != '\0') {
        printf("%s\n", ans + 3);
        exit(0);
    }
    fprintf(stderr, "client: unexpected answer: %s\n", ans);
    exit(EXIT_FAIL);
}

static void do_status(int fd, const char *id)
{
    char req[MAX_LINE], ans[MAX_LINE];

    snprintf(req, sizeof req, "STATUS %s\n", id);
    send_request(fd, req);
    read_answer(fd, ans, sizeof ans);
    check_err(ans);
    /* the server's answer is already the line to print, e.g. T06-7 DONE 0 */
    printf("%s\n", ans);
    if (ends_with(ans, " UNKNOWN"))
        exit(EXIT_UNKNOWN);                  /* exit 2 */
    exit(0);
}

static void do_cancel(int fd, const char *id)
{
    char req[MAX_LINE], ans[MAX_LINE];

    snprintf(req, sizeof req, "CANCEL %s\n", id);
    send_request(fd, req);
    read_answer(fd, ans, sizeof ans);
    check_err(ans);
    printf("%s\n", ans);                    /* print the server's line as it is */
    if (ends_with(ans, " CANCELLED"))
        exit(0);
    if (ends_with(ans, " ALREADY FINISHED"))
        exit(EXIT_FAIL);                     /* exit 1 */
    if (ends_with(ans, " UNKNOWN"))
        exit(EXIT_UNKNOWN);                  /* exit 2 */
    fprintf(stderr, "client: unexpected answer: %s\n", ans);
    exit(EXIT_FAIL);
}

static void do_fetch(int fd, const char *id)
{
    char req[MAX_LINE], ans[MAX_LINE], buf[65536];
    long len;

    snprintf(req, sizeof req, "FETCH %s\n", id);
    send_request(fd, req);
    read_answer(fd, ans, sizeof ans);
    check_err(ans);
    if (ends_with(ans, " UNKNOWN")) {
        printf("%s\n", ans);                 /* contract: stdout, any verb */
        exit(EXIT_UNKNOWN);
    }
    if (ends_with(ans, " NOT FINISHED")) {
        fprintf(stderr, "%s\n", ans);        /* stderr only, nothing on stdout */
        exit(EXIT_FAIL);
    }
    if (strncmp(ans, "DATA ", 5) != 0 || parse_int(ans + 5, &len) != 0 || len < 0) {
        fprintf(stderr, "client: unexpected answer: %s\n", ans);
        exit(EXIT_FAIL);
    }
    /* length prefix: exactly len bytes follow, copied byte for byte */
    while (len > 0) {
        size_t chunk = len > (long)sizeof buf ? sizeof buf : (size_t)len;
        if (read_exact(fd, buf, chunk) != 0) {
            fprintf(stderr, "client: connection lost during fetch\n");
            exit(EXIT_FAIL);
        }
        if (fwrite(buf, 1, chunk, stdout) != chunk) {
            fprintf(stderr, "client: cannot write output\n");
            exit(EXIT_FAIL);
        }
        len -= (long)chunk;
    }
    if (fflush(stdout) != 0)
        exit(EXIT_FAIL);
    exit(0);
}

int main(int argc, char **argv)
{
    const char *host, *port, *verb;
    int fd;

    if (argc < 4)
        usage();
    host = argv[1];
    port = argv[2];
    verb = argv[3];

    if (strcmp(verb, "submit") != 0 && strcmp(verb, "status") != 0 &&
        strcmp(verb, "cancel") != 0 && strcmp(verb, "fetch") != 0)
        usage();
    if (strcmp(verb, "submit") == 0) {
        if (argc < 6 || argc > 7)
            usage();
    } else if (argc != 5) {
        usage();
    }

    /* an id with spaces can never be one the server issued */
    if (strcmp(verb, "submit") != 0 && !id_is_one_word(argv[4])) {
        printf("%s UNKNOWN\n", argv[4]);
        return EXIT_UNKNOWN;
    }

    fd = connect_to(host, port);
    if (fd < 0) {
        fprintf(stderr, "client: cannot connect to %s:%s\n", host, port);
        return EXIT_NOCONN;
    }

    if (strcmp(verb, "submit") == 0)
        do_submit(fd, argc - 4, argv + 4);
    else if (strcmp(verb, "status") == 0)
        do_status(fd, argv[4]);
    else if (strcmp(verb, "cancel") == 0)
        do_cancel(fd, argv[4]);
    else
        do_fetch(fd, argv[4]);
    return 0;   /* not reached */
}