#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stddef.h>

/* Longest line any program sends or accepts, including the newline. */
#define MAX_LINE 4096

/* Write all n bytes of buf to fd. Keeps writing after short writes and
 * EINTR. Never raises SIGPIPE.
 * Returns 0 when every byte was sent, -1 on error. */
int send_all(int fd, const void *buf, size_t n);

/* Read one line (up to and including '\n') into buf, then replace the
 * '\n' (and a '\r' before it) with '\0'. max is the size of buf.
 * Returns  1  a full line was read,
 *          0  the other side closed cleanly before sending any byte,
 *         -1  error, closed half way through a line, or line too long. */
int recv_line(int fd, char *buf, size_t max);

/* Read exactly n bytes into buf (used for fetch output and RESULT bodies).
 * Returns 0 when all n bytes arrived, -1 on error or early close. */
int read_exact(int fd, void *buf, size_t n);

#endif
