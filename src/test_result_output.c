#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

#include "worker_result.h"
#include "protocol.h"

int main(void)
{
    int fd[2];
    WorkerResult result;
    char *output;

    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, fd) == 0);

    assert(send_all(fd[0], "hello\n", 6) == 0);

    assert(receive_worker_result(
        fd[1], "RESULT T06-1 DONE 0 6",
        &result, &output) == 0);

    assert(result.output_len == 6);
    assert(memcmp(output, "hello\n", 6) == 0);

    free(output);
    puts("PASS: receive normal output");

    assert(receive_worker_result(
        fd[1], "RESULT T06-2 DONE 0 0",
        &result, &output) == 0);

    assert(result.output_len == 0);
    assert(output[0] == '\0');

    free(output);
    puts("PASS: receive empty output");

    assert(send_all(fd[0], "A\0B", 3) == 0);

    assert(receive_worker_result(
        fd[1], "RESULT T06-3 DONE 0 3",
        &result, &output) == 0);

    assert(memcmp(output, "A\0B", 3) == 0);

    free(output);
    puts("PASS: receive binary output");

    assert(receive_worker_result(
        fd[1], "RESULT T06-4 DONE 0 65537",
        &result, &output) == -1);

    assert(output == NULL);
    puts("PASS: reject oversized output");

    assert(send_all(fd[0], "abc", 3) == 0);
    close(fd[0]);

    assert(receive_worker_result(
        fd[1], "RESULT T06-5 DONE 0 10",
        &result, &output) == -1);

    assert(output == NULL);
    puts("PASS: detect incomplete output");

    close(fd[1]);

    puts("ALL OUTPUT TESTS PASSED");

    return 0;
}
