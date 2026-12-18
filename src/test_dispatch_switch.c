#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

#include "scheduler.c"

struct job jobs[10];
size_t job_count = 4;

pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;

int set_state_locked(int index, enum state state,
                     int code, enum why reason, int sig)
{
    jobs[index].state = state;
    jobs[index].exit_code = code;
    jobs[index].why = reason;
    jobs[index].signal_no = sig;
    return 0;
}

static void switch_policy(SchedulingPolicy mode)
{
    pthread_mutex_lock(&table_lock);
    policy_set(mode);
    pthread_mutex_unlock(&table_lock);
}

static void finish_job(int worker, const char *id)
{
    WorkerResult result = {0};

    strcpy(result.id, id);
    result.state = DONE;
    result.exit_code = 0;
    result.reason = WHY_NONE;

    assert(scheduler_finish_job(worker, &result) == 0);
}

int main(void)
{
    int fd[2];
    char line[MAX_LINE];

    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, fd) == 0);

    int w = scheduler_add_worker(fd[0], 1);
    assert(w >= 0);

    time_t now = time(NULL);

    int priorities[] = {0, 1, 3, 9};

    for (int i = 0; i < 4; i++) {
        snprintf(jobs[i].id, sizeof(jobs[i].id),
                 "T06-%d", i + 1);

        strcpy(jobs[i].cmd, "echo test");
        jobs[i].state = QUEUED;
        jobs[i].priority = priorities[i];
        jobs[i].timeout = 10;
        jobs[i].submitted = now - 4 + i;
        jobs[i].worker = -1;
    }

    switch_policy(POLICY_FIFO);
    scheduler_dispatch();

    assert(jobs[0].state == RUNNING);
    assert(recv_line(fd[1], line, sizeof(line)) == 1);
    assert(strcmp(line, "JOB T06-1 10 echo test") == 0);

    puts("PASS: FIFO dispatches oldest job");

    switch_policy(POLICY_PRIORITY_AGING);
    scheduler_dispatch();

    assert(jobs[0].state == RUNNING);
    assert(jobs[3].state == QUEUED);
    assert(workers[w].free_slots == 0);

    puts("PASS: policy switch does not interrupt running job");
    puts("PASS: K=1 capacity preserved");

    finish_job(w, "T06-1");

    assert(jobs[3].state == RUNNING);
    assert(recv_line(fd[1], line, sizeof(line)) == 1);
    assert(strcmp(line, "JOB T06-4 10 echo test") == 0);

    puts("PASS: priority dispatches highest priority next");

    switch_policy(POLICY_FIFO);
    finish_job(w, "T06-4");

    assert(jobs[1].state == RUNNING);
    assert(recv_line(fd[1], line, sizeof(line)) == 1);
    assert(strcmp(line, "JOB T06-2 10 echo test") == 0);

    puts("PASS: switching back restores FIFO order");

    finish_job(w, "T06-2");

    assert(jobs[2].state == RUNNING);
    assert(recv_line(fd[1], line, sizeof(line)) == 1);
    assert(strcmp(line, "JOB T06-3 10 echo test") == 0);

    finish_job(w, "T06-3");

    for (int i = 0; i < 4; i++)
        assert(jobs[i].state == DONE);

    puts("PASS: all jobs completed");

    assert(workers[w].free_slots == 1);
    puts("PASS: worker capacity restored");

    close(fd[0]);
    close(fd[1]);

    puts("ALL DISPATCH SWITCH TESTS PASSED");
    return 0;
}
