#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

#include "protocol.h"
#include "worker_result.h"

static int parse_number(const char *text, long min,
                        long max, long *value)
{
    if (!text || !*text)
        return -1;

    char *end;
    errno = 0;

    long n = strtol(text, &end, 10);

    if (errno || *end != '\0' || n < min || n > max)
        return -1;

    *value = n;
    return 0;
}

int parse_worker_result(const char *line, WorkerResult *result)
{
    if (!line || !result || strlen(line) >= MAX_LINE)
        return -1;

    char copy[MAX_LINE];
    strcpy(copy, line);

    char *tokens[7];
    char *save = NULL;
    int count = 0;

    char *token = strtok_r(copy, " ", &save);

    while (token) {
        if (count >= 7)
            return -1;

        tokens[count++] = token;
        token = strtok_r(NULL, " ", &save);
    }

    if (count < 4 || strcmp(tokens[0], "RESULT") != 0)
        return -1;

    if (strlen(tokens[1]) >= sizeof(result->id))
        return -1;

    WorkerResult parsed = {0};

    strcpy(parsed.id, tokens[1]);
    parsed.reason = WHY_NONE;

    long number;

    if (parse_number(tokens[count - 1], 0,
                     MAX_OUTPUT, &number) != 0)
        return -1;

    parsed.output_len = (size_t)number;

    if (count == 5 && strcmp(tokens[2], "DONE") == 0) {
        if (parse_number(tokens[3], 0, INT_MAX, &number) != 0)
            return -1;

        parsed.state = DONE;
        parsed.exit_code = (int)number;

    } else if (count == 5 &&
               strcmp(tokens[2], "KILLED") == 0 &&
               strcmp(tokens[3], "TIMEOUT") == 0) {

        parsed.state = KILLED;
        parsed.reason = WHY_TIMEOUT;

    } else if (count == 6 &&
               strcmp(tokens[2], "KILLED") == 0 &&
               strcmp(tokens[3], "SIGNAL") == 0) {

        if (parse_number(tokens[4], 1, INT_MAX, &number) != 0)
            return -1;

        parsed.state = KILLED;
        parsed.reason = WHY_SIGNAL;
        parsed.signal_no = (int)number;

    } else if (count == 4 &&
               strcmp(tokens[2], "CANCELLED") == 0) {

        parsed.state = CANCELLED;

    } else {
        return -1;
    }

    *result = parsed;
    return 0;
}

int receive_worker_result(int fd, const char *line,
                          WorkerResult *result, char **output)
{
    if (!result || !output)
        return -1;

    *output = NULL;

    if (parse_worker_result(line, result) != 0)
        return -1;

    char *data = malloc(result->output_len + 1);

    if (!data)
        return -1;

    if (result->output_len > 0 &&
        read_exact(fd, data, result->output_len) != 0) {
        free(data);
        return -1;
    }

    data[result->output_len] = '\0';

    *output = data;
    return 0;
}
