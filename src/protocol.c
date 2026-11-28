#include <errno.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "protocol.h"

int send_all(int fd, const void *buf, size_t n)
{
    const char *p = buf;
    while (n > 0) {
        /* MSG_NOSIGNAL: a dead peer gives EPIPE, not a fatal SIGPIPE */
        ssize_t w = send(fd, p, n, MSG_NOSIGNAL);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

int read_exact(int fd, void *buf, size_t n)
{
    char *p = buf;
    while (n > 0) {
        ssize_t r = read(fd, p, n);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (r == 0)             /* closed before all bytes arrived */
            return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

/* One byte per read: no hidden buffer, so recv_line and read_exact can be
 * mixed on the same socket (RESULT line, then its bytes). */
int recv_line(int fd, char *buf, size_t max)
{
    size_t len = 0;

    if (max < 2)
        return -1;
    for (;;) {
        char c;
        ssize_t r = read(fd, &c, 1);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (r == 0)
            return len == 0 ? 0 : -1;   /* clean close vs. cut mid-line */
        if (c == '\n') {
            if (len > 0 && buf[len - 1] == '\r')
                len--;
            buf[len] = '\0';
            return 1;
        }
        if (len + 1 >= max)             /* no room left: line too long */
            return -1;
        buf[len++] = c;
    }
}
