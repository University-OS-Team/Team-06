#include <assert.h>
#include <stdio.h>

#include "scheduler.c"

struct job jobs[10];
size_t job_count = 0;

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
    assert(find_free_worker() == -1);
    puts("PASS: no registered workers");

    int w1 = scheduler_add_worker(10, 1);
    int w2 = scheduler_add_worker(11, 4);
    int w3 = scheduler_add_worker(12, 2);

    assert(w1 >= 0 && w2 >= 0 && w3 >= 0);

    assert(find_free_worker() == w2);
    puts("PASS: worker with most free slots selected");

    workers[w2].free_slots = 1;

    assert(find_free_worker() == w3);
    puts("PASS: selection adapts to available capacity");

    workers[w3].alive = 0;

    assert(find_free_worker() == w1);
    puts("PASS: disconnected worker ignored");

    workers[w1].free_slots = 0;

    assert(find_free_worker() == w2);
    puts("PASS: full worker ignored");

    workers[w1].free_slots = 1;

    assert(find_free_worker() == w1);
    puts("PASS: equal capacity tie resolved");

    workers[w1].free_slots = 0;
    workers[w2].free_slots = 0;

    assert(find_free_worker() == -1);
    puts("PASS: no available workers");

    puts("ALL WORKER SELECTION TESTS PASSED");

    return 0;
}
