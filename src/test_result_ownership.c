#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>

#include "job_manager.h"
#include "scheduler.h"

struct job jobs[10];
size_t job_count = 1;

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

int main(void)
{
    int a[2], b[2];

    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, a) == 0);
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, b) == 0);

    int w1 = scheduler_add_worker(a[0], 1);
    int w2 = scheduler_add_worker(b[0], 1);

    assert(w1 >= 0 && w2 >= 0 && w1 != w2);

    strcpy(jobs[0].id, "T06-1");
    jobs[0].state = RUNNING;
    jobs[0].worker = w1;

    assert(scheduler_validate_result(w1, "T06-1") == 0);
    puts("PASS: correct worker");

    assert(scheduler_validate_result(w2, "T06-1") == -1);
    puts("PASS: wrong worker rejected");

    assert(scheduler_validate_result(w1, "T06-99") == -1);
    puts("PASS: unknown job rejected");

    assert(scheduler_validate_result(-1, "T06-1") == -1);
    puts("PASS: invalid worker rejected");

    assert(scheduler_validate_result(w1, NULL) == -1);
    puts("PASS: null job ID rejected");

    jobs[0].state = DONE;

    assert(scheduler_validate_result(w1, "T06-1") == -1);
    puts("PASS: finished job rejected");

    jobs[0].state = QUEUED;

    assert(scheduler_validate_result(w1, "T06-1") == -1);
    puts("PASS: queued job rejected");

    jobs[0].state = DONE;

    assert(scheduler_worker_disconnected(w1) == 0);

    jobs[0].state = RUNNING;
    jobs[0].worker = w1;

    assert(scheduler_validate_result(w1, "T06-1") == -1);
    puts("PASS: disconnected worker rejected");

    close(a[0]);
    close(a[1]);
    close(b[0]);
    close(b[1]);

    puts("ALL OWNERSHIP TESTS PASSED");

    return 0;
}
