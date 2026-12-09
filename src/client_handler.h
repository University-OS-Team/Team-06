#ifndef CLIENT_HANDLER_H
#define CLIENT_HANDLER_H

/* Answer one client request.
 * first_line is the request line the connection thread already read
 * (without the newline). Sends exactly one answer, then returns.
 * It does NOT close fd: the connection thread closes it when it ends. */
void handle_client(int fd, const char *first_line);

#endif
