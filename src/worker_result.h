#ifndef WORKER_RESULT_H
#define WORKER_RESULT_H

#include <stddef.h>
#include "job_manager.h"

typedef struct {
    char id[32];
    enum state state;
    int exit_code;
    enum why reason;
    int signal_no;
    size_t output_len;
} WorkerResult;

int parse_worker_result(const char *line, WorkerResult *result);

int receive_worker_result(int fd, const char *line,
                          WorkerResult *result, char **output);

#endif
