#ifndef POLICY_H
#define POLICY_H

#include <stddef.h>
#include "job_manager.h"

#define AGE_STEP 10
#define AGING_SECONDS AGE_STEP
#define MAX_PRIORITY 9

typedef enum {
    POLICY_FIFO,
    POLICY_PRIORITY_AGING
} SchedulingPolicy;

/* In the running server, callers must hold table_lock
   when reading or changing the current policy. */
void policy_set(SchedulingPolicy mode);
SchedulingPolicy policy_get(void);

/* Select oldest queued job. Caller holds table_lock. */
struct job *policy_fifo(struct job *jobs, size_t count);

/* Select using current policy. Caller holds table_lock. */
struct job *policy_next(struct job *jobs, size_t count);

/* Priority with aging at an explicit time.
   Caller holds table_lock. */
struct job *policy_next_at(struct job *jobs,
                           size_t count,
                           time_t now);

#endif
