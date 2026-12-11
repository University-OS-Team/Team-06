#include "policy.h"
#include <stdio.h>

static SchedulingPolicy current_policy = POLICY_PRIORITY_AGING;

void policy_set(SchedulingPolicy mode)
{
    if (mode == POLICY_FIFO ||
        mode == POLICY_PRIORITY_AGING)
        current_policy = mode;
}

SchedulingPolicy policy_get(void)
{
    return current_policy;
}

struct job *policy_fifo(struct job *jobs, size_t count)
{
    if (jobs == NULL)
        return NULL;

    struct job *oldest = NULL;

    for (size_t i = 0; i < count; i++) {
        if (jobs[i].state != QUEUED)
            continue;

        if (oldest == NULL ||
            jobs[i].submitted < oldest->submitted)
            oldest = &jobs[i];
    }

    return oldest;
}

static int effective_priority(const struct job *job, time_t now)
{
    double waited = difftime(now, job->submitted);
    if (waited < 0)
        waited = 0;

    /* Cap before converting to int, even for very old jobs. */
    double bonus = waited / AGING_SECONDS;
    if (bonus >= MAX_PRIORITY - job->priority)
        return MAX_PRIORITY;

    return job->priority + (int)bonus;
}

struct job *policy_next_at(struct job *jobs, size_t count, time_t now)
{
    struct job *best = NULL;
    int best_priority = -1;

    if (jobs == NULL)
        return NULL;

    for (size_t i = 0; i < count; i++) {
        if (jobs[i].state != QUEUED)
            continue;

        int priority = effective_priority(&jobs[i], now);
        if (best == NULL || priority > best_priority ||
            (priority == best_priority &&
             jobs[i].submitted < best->submitted)) {
            best = &jobs[i];
            best_priority = priority;
        }
    }
    return best;
}

struct job *policy_next(struct job *jobs, size_t count)
{
    time_t now = time(NULL);

    struct job *best;

    if (current_policy == POLICY_FIFO)
        best = policy_fifo(jobs, count);
    else
        best = policy_next_at(jobs, count, now);

    if (best != NULL) {
        double waited = difftime(now, best->submitted);

        if (waited < 0)
            waited = 0;

        printf("sched: pick %s prio=%d eff=%d waited=%.0fs\n",
               best->id,
               best->priority,
               effective_priority(best, now),
               waited);

        fflush(stdout);
    }

    return best;
}
