#include <stdio.h>
#include <pthread.h>
#include "scheduler.h"
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include "job_manager.h"
#include "policy.h"
#include "protocol.h"
#include "recovery.h"

extern struct job jobs[];
extern size_t job_count;
int set_state_locked(int job_index, enum state new_state, int exit_code, enum why why_reason, int signal_no);

static Worker workers[MAX_WORKERS];
static int worker_count = 0;

static pthread_mutex_t dispatch_lock = PTHREAD_MUTEX_INITIALIZER;

static pthread_cond_t job_changed =
    PTHREAD_COND_INITIALIZER;


int scheduler_add_worker(int fd, int k)
{
    if (fd < 0 || k <= 0)
        return -1;

    pthread_mutex_lock(&table_lock);

    if (worker_count >= MAX_WORKERS) {
        pthread_mutex_unlock(&table_lock);
        return -1;
    }

    for (int i = 0; i < worker_count; i++) {
        if (workers[i].fd == fd && workers[i].alive) {
            pthread_mutex_unlock(&table_lock);
            return -1;
        }
    }

    int id = worker_count++;

    workers[id].fd = fd;
    workers[id].k = k;
    workers[id].free_slots = k;
    workers[id].alive = 1;

    printf("server: worker registered fd=%d K=%d free=%d\n",
           fd, k, k);

    pthread_mutex_unlock(&table_lock);

    return id;
}

int scheduler_release_slot(int worker_id)
{
    pthread_mutex_lock(&table_lock);
    if (worker_id < 0 || worker_id >= worker_count ||
        !workers[worker_id].alive ||
        workers[worker_id].free_slots >= workers[worker_id].k) {
        pthread_mutex_unlock(&table_lock);
        return -1;
    }
    workers[worker_id].free_slots++;
    pthread_mutex_unlock(&table_lock);
    return 0;
}

void scheduler_print_workers(void)
{
    pthread_mutex_lock(&table_lock);

    printf("\nWorker Table:\n");
    printf("ID\tFD\tK\tFree\tAlive\n");

    for (int i = 0; i < worker_count; i++) {
        printf("%d\t%d\t%d\t%d\t%d\n",
               i,
               workers[i].fd,
               workers[i].k,
               workers[i].free_slots,
               workers[i].alive);
    }

    pthread_mutex_unlock(&table_lock);
}

/* Caller must hold table_lock. */
static int find_free_worker(void)
{
    int best = -1;
    int max_free = 0;

    for (int i = 0; i < worker_count; i++) {
        if (workers[i].alive &&
            workers[i].free_slots > max_free) {

            best = i;
            max_free = workers[i].free_slots;
        }
    }

    return best;
}

/* Caller must hold table_lock. */
static int requeue_worker_jobs(int worker_id)
{
    int result = 0;

    workers[worker_id].alive = 0;
    workers[worker_id].free_slots = 0;

    for (size_t i = 0; i < job_count; i++) {
        if (jobs[i].state == RUNNING &&
            jobs[i].worker == worker_id) {

            if (set_state_locked((int)i, QUEUED,
                                 0, WHY_NONE, 0) == 0) {
                jobs[i].worker = -1;
            } else {
                result = -1;
                fprintf(stderr, "Cannot requeue %s\n",
                        jobs[i].id);
            }
        }
    }

    pthread_cond_broadcast(&job_changed);
    return result;
}

void scheduler_dispatch(void)
{
    pthread_mutex_lock(&dispatch_lock);

    while (1) {
        pthread_mutex_lock(&table_lock);

        int worker_id = find_free_worker();

        if (worker_id < 0) {
            pthread_mutex_unlock(&table_lock);
            break;
        }

        struct job *job = policy_next(jobs, job_count);

        if (job == NULL) {
            pthread_mutex_unlock(&table_lock);
            break;
        }

        char line[MAX_LINE];

        int len = snprintf(line, sizeof(line),
                           "JOB %s %d %s\n",
                           job->id, job->timeout, job->cmd);

        if (len < 0 || len >= (int)sizeof(line)) {
            pthread_mutex_unlock(&table_lock);
            break;
        }

        int job_index = (int)(job - jobs);
        int fd = dup(workers[worker_id].fd);

        if (fd < 0) {
            pthread_mutex_unlock(&table_lock);
            break;
        }

        if (set_state_locked(job_index, RUNNING,
                             0, WHY_NONE, 0) != 0) {
            close(fd);
            pthread_mutex_unlock(&table_lock);
            break;
        }

        job->worker = worker_id;
        workers[worker_id].free_slots--;

        pthread_mutex_unlock(&table_lock);

        int sent = send_all(fd, line, (size_t)len);

        if (sent == 0) {
            printf("server: job sent %.*s worker=%d\n",
                   (int)strcspn(line + 4, " "),
                   line + 4, worker_id);
            fflush(stdout);
        } else {
            shutdown(fd, SHUT_RDWR);
        }

        close(fd);

        if (sent != 0) {
            fprintf(stderr, "Dispatch failed for worker %d\n",
                    worker_id);

            pthread_mutex_lock(&table_lock);

            int result = requeue_worker_jobs(worker_id);

            pthread_mutex_unlock(&table_lock);

            if (result != 0)
                break;
        }
    }

    pthread_mutex_unlock(&dispatch_lock);
}

int scheduler_worker_disconnected(int worker_id)
{
    pthread_mutex_lock(&table_lock);

    if (worker_id < 0 || worker_id >= worker_count) {
        pthread_mutex_unlock(&table_lock);
        return -1;
    }

    int result = requeue_worker_jobs(worker_id);

    pthread_mutex_unlock(&table_lock);

    if (result == 0)
        scheduler_dispatch();

    return result;
}

int scheduler_validate_result(int worker_id, const char *job_id)
{
    if (job_id == NULL)
        return -1;

    int result = -1;

    pthread_mutex_lock(&table_lock);

    if (worker_id >= 0 &&
        worker_id < worker_count &&
        workers[worker_id].alive) {

        for (size_t i = 0; i < job_count; i++) {
            if (strcmp(jobs[i].id, job_id) == 0 &&
                jobs[i].state == RUNNING &&
                jobs[i].worker == worker_id) {

                result = 0;
                break;
            }
        }
    }

    pthread_mutex_unlock(&table_lock);

    return result;
}

static int save_output(const struct job *job,
                       const char *output, size_t len)
{
    char temporary[300];

    if (len > 65536 || (len > 0 && output == NULL))
        return -1;

    int n = snprintf(temporary, sizeof(temporary),
                     "%s.tmp", job->out_path);

    if (n < 0 || n >= (int)sizeof(temporary))
        return -1;

    FILE *file = fopen(temporary, "wb");

    if (!file)
        return -1;

    int ok = 1;

    if (len > 0 && fwrite(output, 1, len, file) != len)
        ok = 0;

    if (fflush(file) != 0 || fsync(fileno(file)) != 0)
        ok = 0;

    if (fclose(file) != 0)
        ok = 0;

    if (!ok || rename(temporary, job->out_path) != 0) {
        unlink(temporary);
        return -1;
    }

    int directory = open("out", O_RDONLY | O_DIRECTORY);

    if (directory < 0)
        return -1;

    int result = fsync(directory);
    close(directory);

    return result;
}

static int finish_job(int worker_id,
                      const WorkerResult *result,
                      const char *output,
                      int store_output)
{
    if (result == NULL)
        return -1;

    if (result->state != DONE &&
        result->state != KILLED &&
        result->state != CANCELLED)
        return -1;

    int completed = -1;

    pthread_mutex_lock(&table_lock);

    if (worker_id >= 0 &&
        worker_id < worker_count &&
        workers[worker_id].alive &&
        workers[worker_id].free_slots <
        workers[worker_id].k) {

        for (size_t i = 0; i < job_count; i++) {
            if (strcmp(jobs[i].id, result->id) != 0 ||
                jobs[i].state != RUNNING ||
                jobs[i].worker != worker_id)
                continue;

            if (store_output &&
                save_output(&jobs[i], output,
                            result->output_len) != 0)
                break;

            if (set_state_locked(
                    (int)i,
                    result->state,
                    result->exit_code,
                    result->reason,
                    result->signal_no) == 0) {

                jobs[i].worker = -1;
                workers[worker_id].free_slots++;
                completed = 0;
                pthread_cond_broadcast(&job_changed);
            }

            break;
        }
    }

    pthread_mutex_unlock(&table_lock);

    if (completed == 0) {
        printf("server: job finished %s\n", result->id);
        fflush(stdout);

        scheduler_dispatch();
    }

    return completed;
}

int scheduler_finish_job(int worker_id,
                         const WorkerResult *result)
{
    return finish_job(worker_id, result, NULL, 0);
}

int scheduler_finish_job_with_output(
        int worker_id, const WorkerResult *result,
        const char *output)
{
    return finish_job(worker_id, result, output, 1);
}


int scheduler_cancel_job(const char *id)
{
    if (!id)
        return -1;

    for (int attempt = 0; attempt < 3; attempt++) {
        pthread_mutex_lock(&dispatch_lock);
        pthread_mutex_lock(&table_lock);

        int index = -1;

        for (size_t i = 0; i < job_count; i++) {
            if (strcmp(jobs[i].id, id) == 0) {
                index = (int)i;
                break;
            }
        }

        int result = -1;
        int fd = -1;
        int worker_id = -1;
        char message[64];

        if (index >= 0) {
            if (jobs[index].state == QUEUED) {
                result = set_state_locked(
                    index, CANCELLED, 0, WHY_NONE, 0
                ) == 0 ? 0 : -2;

            } else if (jobs[index].state != RUNNING) {
                result = 1;

            } else {
                result = -2;
                worker_id = jobs[index].worker;

                if (worker_id >= 0 &&
                    worker_id < worker_count &&
                    workers[worker_id].alive) {

                    fd = dup(workers[worker_id].fd);

                    snprintf(message, sizeof(message),
                             "CANCEL %s\n", id);
                }
            }
        }

        pthread_mutex_unlock(&table_lock);

        if (fd < 0) {
            pthread_mutex_unlock(&dispatch_lock);
            return result;
        }

        if (send_all(fd, message, strlen(message)) != 0)
            shutdown(fd, SHUT_RDWR);

        close(fd);

        pthread_mutex_unlock(&dispatch_lock);

        struct timespec deadline;

        if (clock_gettime(CLOCK_REALTIME, &deadline) != 0)
            return -2;

        deadline.tv_sec += 5;

        pthread_mutex_lock(&table_lock);

        while (jobs[index].state == RUNNING &&
               jobs[index].worker == worker_id) {

            int rc = pthread_cond_timedwait(
                &job_changed, &table_lock, &deadline
            );

            if (rc != 0)
                break;
        }

        enum state current = jobs[index].state;
        int assigned_worker = jobs[index].worker;

        pthread_mutex_unlock(&table_lock);

        if (current == CANCELLED)
            return 0;

        if (current == DONE || current == KILLED)
            return 1;

        if (current == RUNNING &&
            assigned_worker == worker_id)
            return -2;

        /* Worker changed or disconnected: retry safely. */
    }

    return -2;
}
