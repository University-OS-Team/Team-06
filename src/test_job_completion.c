#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>

#include "scheduler.c"

struct job jobs[10];
size_t job_count = 2;

pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;

static int journal_failure = 0;

int set_state_locked(int index, enum state state,
                     int code, enum why reason, int sig)
{
    if (journal_failure)
        return -1;

    jobs[index].state = state;
    jobs[index].exit_code = code;
    jobs[index].why = reason;
    jobs[index].signal_no = sig;

    return 0;
}

int main(void)
{
    int fd[2];

    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, fd) == 0);

    int w = scheduler_add_worker(fd[0], 1);

    assert(w >= 0);

    strcpy(jobs[0].id, "T06-1");
    jobs[0].state = RUNNING;
    jobs[0].worker = w;

    workers[w].free_slots = 0;

    strcpy(jobs[1].id, "T06-2");
    strcpy(jobs[1].cmd, "echo next");
    jobs[1].state = QUEUED;
    jobs[1].timeout = 10;
    jobs[1].priority = 5;
    jobs[1].submitted = time(NULL);
    jobs[1].worker = -1;

    WorkerResult result = {0};

    strcpy(result.id, "T06-1");
    result.state = DONE;
    result.exit_code = 0;
    result.reason = WHY_NONE;

    journal_failure = 1;

    assert(scheduler_finish_job(w, &result) == -1);
    assert(jobs[0].state == RUNNING);
    assert(workers[w].free_slots == 0);

    puts("PASS: journal failure preserves state and slot");

    journal_failure = 0;

    assert(scheduler_finish_job(w, &result) == 0);
    assert(jobs[0].state == DONE);
    assert(jobs[0].worker == -1);

    puts("PASS: successful job completion");

    assert(jobs[1].state == RUNNING);
    assert(jobs[1].worker == w);
    assert(workers[w].free_slots == 0);

    puts("PASS: automatic next job dispatch");

    char line[MAX_LINE];

    assert(recv_line(fd[1], line, sizeof(line)) == 1);
    assert(strcmp(line, "JOB T06-2 10 echo next") == 0);

    puts("PASS: next JOB message correct");

    assert(scheduler_finish_job(w, &result) == -1);
    assert(workers[w].free_slots == 0);

    puts("PASS: duplicate result rejected");

    strcpy(result.id, "T06-2");

    result.state = KILLED;
    result.reason = WHY_TIMEOUT;

    assert(scheduler_finish_job(w, &result) == 0);
    assert(jobs[1].state == KILLED);
    assert(jobs[1].why == WHY_TIMEOUT);

    puts("PASS: timeout completion");

    assert(workers[w].free_slots == 1);

    puts("PASS: worker slot released");

    assert(scheduler_finish_job(w, &result) == -1);
    assert(workers[w].free_slots == 1);

    puts("PASS: slot overflow prevented");

    close(fd[0]);
    close(fd[1]);

    puts("ALL COMPLETION TESTS PASSED");

    return 0;
}
