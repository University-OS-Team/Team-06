#ifndef JOB_API_H
#define JOB_API_H
/* The functions the request handler (client_handler.c) calls.
 * Nurullo implements them in job_manager.c. Each one takes table_lock
 * inside, so the handler never touches a job field or the lock itself. */

#include <stddef.h>

/* Put a new job in the table (and the journal), write its id into id.
 * Returns 0 = the job is saved, -1 = it could not be saved (nothing changed). */
int submit_job(const char *cmd, int timeout, int priority, char *id, size_t id_size);

/* Write the status line, for example "T06-7 DONE 0" or "T06-7 QUEUED", into line.
 * Returns 0 = found, -1 = the server never issued this id. */
int job_status(const char *id, char *line, size_t size);

/* Cancel a job.
 * Returns 0 = it is CANCELLED now (it was QUEUED or RUNNING),
 *         1 = it had already finished, -1 = unknown id,
 *        -2 = cancellation could not be confirmed. */
int job_cancel(const char *id);

/* Get the output of a finished job. On 0, *data is a malloc'ed buffer the
 * caller must free (it may be NULL when *len is 0).
 * Returns 0 = finished, 1 = not finished yet, -1 = unknown id. */
int job_output(const char *id, char **data, size_t *len);

/* Behruz's: try to start queued jobs on free workers. Called after a submit. */
void scheduler_dispatch(void);

#endif
