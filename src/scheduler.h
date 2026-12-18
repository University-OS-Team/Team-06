#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "worker_result.h"

#define MAX_WORKERS 128

typedef struct {
    int fd;
    int k;
    int free_slots;
    int alive;
} Worker;

int scheduler_add_worker(int fd, int k);
/* Returns 0 on release, -1 for invalid, inactive or full worker. */
int scheduler_release_slot(int worker_id);
void scheduler_print_workers(void);
void scheduler_dispatch(void);
int scheduler_worker_disconnected(int worker_id);
int scheduler_validate_result(int worker_id, const char *job_id);

/* Caller must ensure output has been saved. */
int scheduler_finish_job(int worker_id,
                         const WorkerResult *result);

int scheduler_finish_job_with_output(
        int worker_id, const WorkerResult *result,
        const char *output);

int scheduler_cancel_job(const char *id);

#endif
