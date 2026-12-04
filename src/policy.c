#include "policy.h"

struct job *policy_next(struct job *jobs, size_t count)
{
    if (jobs == NULL)
        return NULL;

    struct job *oldest = NULL;

    for (size_t i = 0; i < count; i++) {
        if (jobs[i].state != QUEUED)
            continue;

        if (oldest == NULL ||
            jobs[i].submitted < oldest->submitted) {
            oldest = &jobs[i];
        }
    }

    return oldest;
}
