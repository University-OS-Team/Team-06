#ifndef POLICY_H
#define POLICY_H

#include <stddef.h>
#include "job_manager.h"

#define AGING_SECONDS 10
#define MAX_PRIORITY 9

/* Select the highest effective priority queued job; oldest wins ties.
   Caller must hold table_lock. */
struct job *policy_next(struct job *jobs, size_t count);

/* Same policy with an explicit clock, for deterministic tests. */
struct job *policy_next_at(struct job *jobs, size_t count, time_t now);

#endif
