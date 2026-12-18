#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>

#include "recovery.h"
#include "journal.h"

extern int jfd;
extern struct job jobs[];
extern size_t job_count;

/* [Nurullo 2] Status text */
const char *get_status_text(struct job *j)
{
    static char buf[64];

    switch (j->state) {
    case QUEUED:
        return "QUEUED";
    case RUNNING:
        return "RUNNING";
    case CANCELLED:
        return "CANCELLED";
    case DONE:
        snprintf(buf, sizeof(buf), "DONE %d", j->exit_code);
        return buf;
    case KILLED:
        if (j->why == WHY_TIMEOUT)
            return "KILLED TIMEOUT";
        if (j->why == WHY_SIGNAL) {
            snprintf(buf, sizeof(buf), "KILLED SIGNAL %d", j->signal_no);
            return buf;
        }
        return "KILLED";
    }
    return "UNKNOWN";
}

/* [Nurullo 3] Assumes table_lock is already held by caller */
int set_state_locked(int job_index, enum state new_state,
                     int exit_code, enum why why_reason, int signal_no)
{
    if (job_index < 0 || (size_t)job_index >= job_count)
        return -1;

    char line[JOURNAL_LINE];

    snprintf(line, sizeof(line), "STATE %s %d %d %d %d",
             jobs[job_index].id,
             (int)new_state,
             exit_code,
             (int)why_reason,
             signal_no);

    /* Write first */
    if (journal_append(jfd, line) != 0)
        return -1;

    /* Apply to memory second */
    jobs[job_index].state = new_state;
    jobs[job_index].exit_code = exit_code;
    jobs[job_index].why = why_reason;
    jobs[job_index].signal_no = signal_no;

    return 0;
}

/* [Nurullo 3] Locks, then changes state */
int set_state(int job_index, enum state new_state,
              int exit_code, enum why why_reason, int signal_no)
{
    pthread_mutex_lock(&table_lock);
    int result = set_state_locked(job_index, new_state,
                                  exit_code, why_reason, signal_no);
    pthread_mutex_unlock(&table_lock);
    return result;
}

/* [Nurullo 8] Replay one line from jobs.log at startup */
void apply_line(const char *line)
{
    char type[16];
    char id[32];

    if (sscanf(line, "%15s", type) != 1)
        return;

    if (strcmp(type, "SUBMIT") == 0) {
        int timeout, priority, offset = 0;

        if (job_count >= MAX_JOBS)
            return;

        if (sscanf(line, "%*s %31s %d %d%n",
                   id, &timeout, &priority, &offset) == 3 &&
            offset > 0 &&
            line[offset] == ' ' &&
            strlen(line + offset + 1) < sizeof(jobs[0].cmd)) {

            struct job *job = &jobs[job_count];

            memset(job, 0, sizeof(*job));
            strcpy(job->id, id);
            strcpy(job->cmd, line + offset + 1);

            job->timeout = timeout;
            job->priority = priority;
            job->state = QUEUED;
            job->submitted = time(NULL);
            job->worker = -1;

            snprintf(job->out_path, sizeof(job->out_path),
                     "out/%s.out", id);

            job_count++;
        }
    } else if (strcmp(type, "STATE") == 0) {
        int st, code, why, sig;

        if (sscanf(line, "%*s %31s %d %d %d %d",
                   id, &st, &code, &why, &sig) == 5) {
            for (size_t i = 0; i < job_count; i++) {
                if (strcmp(jobs[i].id, id) == 0) {
                    jobs[i].state = (enum state)st;
                    jobs[i].exit_code = code;
                    jobs[i].why = (enum why)why;
                    jobs[i].signal_no = sig;
                    break;
                }
            }
        }
    }
}

