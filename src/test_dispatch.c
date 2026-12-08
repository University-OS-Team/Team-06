#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

#include "scheduler.c"

struct job jobs[100];
size_t job_count = 0;
pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;

/* Mock Nurullo's pending function. */
int set_state_locked(int index, enum state state,
                     int code, enum why reason, int sig)
{
    jobs[index].state = state;
    jobs[index].exit_code = code;
    jobs[index].why = reason;
    jobs[index].signal_no = sig;
    return 0;
}

int main(void)
{
    int a[2], b[2];
    char line[MAX_LINE];

    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, a) == 0);
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, b) == 0);

    int w1 = scheduler_add_worker(a[0], 1);

    strcpy(jobs[0].id, "T06-1");
    strcpy(jobs[0].cmd, "echo low");
    jobs[0].priority = 1;
    jobs[0].timeout = 10;
    jobs[0].state = QUEUED;
    jobs[0].submitted = time(NULL);

    jobs[1] = jobs[0];
    strcpy(jobs[1].id, "T06-2");
    strcpy(jobs[1].cmd, "echo high");
    jobs[1].priority = 9;

    job_count = 2;

    scheduler_dispatch();

    assert(jobs[1].state == RUNNING);
    assert(jobs[0].state == QUEUED);
    assert(jobs[1].worker == w1);
    puts("PASS: priority selection");

    assert(workers[w1].free_slots == 0);
    puts("PASS: slot reservation");

    assert(recv_line(a[1], line, sizeof(line)) == 1);
    assert(strcmp(line, "JOB T06-2 10 echo high") == 0);
    puts("PASS: JOB protocol");

    scheduler_dispatch();
    assert(jobs[0].state == QUEUED);
    puts("PASS: worker capacity limit");

    close(a[1]);
    assert(scheduler_worker_disconnected(w1) == 0);
    assert(jobs[1].state == QUEUED);
    assert(workers[w1].alive == 0);
    puts("PASS: disconnected worker recovery");

    int w2 = scheduler_add_worker(b[0], 1);
    scheduler_dispatch();

    assert(jobs[1].state == RUNNING);
    assert(jobs[1].worker == w2);
    puts("PASS: job reassignment");

    assert(recv_line(b[1], line, sizeof(line)) == 1);

    close(b[1]);

    jobs[1].state = DONE;
    assert(scheduler_release_slot(w2) == 0);

    scheduler_dispatch();

    assert(jobs[0].state == QUEUED);
    assert(workers[w2].alive == 0);
    puts("PASS: failed-send recovery");

    close(a[0]);
    close(b[0]);

    puts("ALL DISPATCH TESTS PASSED");
    return 0;
}
