#include <assert.h>
#include <stdio.h>
#include <pthread.h>
/* White-box tests: include implementation to simulate occupied slots.
 * Link with policy.c and protocol.c, not scheduler.c. */
#ifdef SCHEDULER_WHITEBOX_TEST
#include "scheduler.c"
#else
#include "scheduler.h"
#endif

#include "job_manager.h"
#include <stddef.h>

/* Mock job table and recovery dependencies for scheduler tests. */
struct job jobs[100];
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

#ifdef SCHEDULER_WHITEBOX_TEST
static void *release(void *arg)
{
    int id = *(int *)arg;
    scheduler_release_slot(id);
    return NULL;
}
#endif

int main(void)
{
    int a = scheduler_add_worker(5, 1);
    int b = scheduler_add_worker(6, 3);
    assert(a >= 0 && b >= 0 && a != b);
    puts("PASS: worker registration");
    assert(scheduler_release_slot(-1) == -1);
    assert(scheduler_release_slot(MAX_WORKERS) == -1);
    puts("PASS: invalid worker IDs");
    assert(scheduler_release_slot(a) == -1);
    puts("PASS: full worker rejects release");
#ifdef SCHEDULER_WHITEBOX_TEST
    workers[b].free_slots = 0;
    assert(scheduler_release_slot(b) == 0);
    assert(workers[b].free_slots == 1);
    puts("PASS: occupied slot released");
    pthread_t threads[8];
    for (int i = 0; i < 8; i++)
        assert(pthread_create(&threads[i], NULL, release, &b) == 0);
    for (int i = 0; i < 8; i++)
        assert(pthread_join(threads[i], NULL) == 0);
    assert(workers[b].free_slots == 3);
    assert(workers[a].free_slots == 1);
    puts("PASS: concurrent releases capped at capacity");
    workers[b].alive = 0;
    workers[b].free_slots = 0;
    assert(scheduler_release_slot(b) == -1);
    assert(workers[b].free_slots == 0);
    puts("PASS: inactive worker rejected");
#endif
    scheduler_print_workers();
    return 0;
}
