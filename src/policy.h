#ifndef POLICY_H
#define POLICY_H

#include <stddef.h>
#include "job_manager.h"

/* Select the oldest queued job.
   Caller must hold table_lock. */
struct job *policy_next(struct job *jobs, size_t count);

#endif
