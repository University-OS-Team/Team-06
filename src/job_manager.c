#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

#include "job_manager.h"
#include "job_api.h"
#include "journal.h"
#include "recovery.h"
#include "scheduler.h"

#define MAX_OUTPUT_BYTES 65536UL  /* 64 KiB fetch limit, stated in report */

struct job jobs[MAX_JOBS];
size_t job_count = 0;
int jfd = -1;

pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;

static unsigned long next_id = 1;

static int find_job(const char *id)
{
    for (size_t i = 0; i < job_count; i++) {
        if (strcmp(jobs[i].id, id) == 0)
            return (int)i;
    }
    return -1;
}

int job_manager_init(void)
{
    struct stat info;

    if (mkdir("out", 0755) < 0 && errno != EEXIST)
        return -1;

    if (stat("out", &info) < 0 || !S_ISDIR(info.st_mode))
        return -1;

    /* 1. Open journal for appending first (cuts torn last line if any) */
    jfd = journal_open("jobs.log");
    if (jfd < 0)
        return -1;

    /* 2. Replay from the top */
    int reader = journal_read_open("jobs.log");
    if (reader < 0)
        goto fail;

    char line[JOURNAL_LINE];
    while (journal_next(reader, line, sizeof(line)) == 1)
        apply_line(line);
    journal_read_close(reader);

    /* 3. Continue ids after the highest T06-N, and requeue RUNNING jobs */
    for (size_t i = 0; i < job_count; i++) {
        if (strncmp(jobs[i].id, "T06-", 4) == 0) {
            char *end;
            errno = 0;
            unsigned long number = strtoul(jobs[i].id + 4, &end, 10);

            if (!errno && *end == '\0' && number >= next_id) {
                if (number == ULONG_MAX)
                    goto fail;
                next_id = number + 1;
            }
        }

        jobs[i].worker = -1;

        if (jobs[i].state == RUNNING &&
            set_state((int)i, QUEUED, 0, WHY_NONE, 0) != 0)
            goto fail;
    }

    return 0;

fail:
    close(jfd);
    jfd = -1;
    return -1;
}

void job_manager_shutdown(void)
{
    if (jfd >= 0)
        close(jfd);
    jfd = -1;
}

int submit_job(const char *cmd, int timeout, int priority,
               char *id, size_t id_size)
{
    if (!cmd || !id || !*cmd ||
        strlen(cmd) >= sizeof(jobs[0].cmd) ||
        strchr(cmd, '\n') ||
        timeout <= 0 ||
        priority < 0 || priority > 9)
        return -1;

    pthread_mutex_lock(&table_lock);

    if (job_count >= MAX_JOBS || next_id == ULONG_MAX)
        goto fail;

    struct job job;
    memset(&job, 0, sizeof(job));

    int n = snprintf(job.id, sizeof(job.id), "T06-%lu", next_id);
    if (n < 0 || n >= (int)sizeof(job.id) || (size_t)n >= id_size)
        goto fail;

    strcpy(job.cmd, cmd);
    job.timeout = timeout;
    job.priority = priority;
    job.state = QUEUED;
    job.submitted = time(NULL);
    job.worker = -1;

    snprintf(job.out_path, sizeof(job.out_path),
             "out/%s.out", job.id);

    char line[JOURNAL_LINE];
    n = snprintf(line, sizeof(line), "SUBMIT %s %d %d %s",
                 job.id, timeout, priority, cmd);

    if (n < 0 || n >= (int)sizeof(line) ||
        journal_append(jfd, line) != 0)
        goto fail;

    jobs[job_count++] = job;
    next_id++;
    strcpy(id, job.id);

    pthread_mutex_unlock(&table_lock);
    return 0;

fail:
    pthread_mutex_unlock(&table_lock);
    return -1;
}

int job_status(const char *id, char *line, size_t size)
{
    if (!id || !line || size == 0)
        return -1;

    pthread_mutex_lock(&table_lock);

    int index = find_job(id);
    int result = -1;

    if (index >= 0) {
        int n = snprintf(line, size, "%s %s",
                         jobs[index].id,
                         get_status_text(&jobs[index]));
        if (n >= 0 && (size_t)n < size)
            result = 0;
    }

    pthread_mutex_unlock(&table_lock);
    return result;
}

int job_cancel(const char *id)
{
    if (!id)
        return -1;
    return scheduler_cancel_job(id);
}

int job_output(const char *id, char **data, size_t *len)
{
    if (!id || !data || !len)
        return -1;

    *data = NULL;
    *len = 0;

    pthread_mutex_lock(&table_lock);

    int index = find_job(id);
    int result = -1;

    if (index < 0)
        goto done;

    if (jobs[index].state == QUEUED ||
        jobs[index].state == RUNNING) {
        result = 1; /* not finished yet */
        goto done;
    }

    FILE *file = fopen(jobs[index].out_path, "rb");
    if (!file) {
        /* Cancelled job may legitimately have no output file */
        if (errno == ENOENT && jobs[index].state == CANCELLED)
            result = 0;
        goto done;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        goto done;
    }

    long file_size = ftell(file);
    if (file_size < 0) {
        fclose(file);
        goto done;
    }

    long to_read = file_size > (long)MAX_OUTPUT_BYTES
                       ? (long)MAX_OUTPUT_BYTES
                       : file_size;

    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        goto done;
    }

    if (to_read == 0) {
        fclose(file);
        result = 0;
        goto done;
    }

    char *buffer = malloc((size_t)to_read);
    if (!buffer) {
        fclose(file);
        goto done;
    }

    size_t received = fread(buffer, 1, (size_t)to_read, file);
    fclose(file);

    if (received != (size_t)to_read) {
        free(buffer);
        goto done;
    }

    *data = buffer;
    *len = received;
    result = 0;

done:
    pthread_mutex_unlock(&table_lock);
    return result;
}
