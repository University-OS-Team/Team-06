#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

#define send_all mock_send_all
#include "scheduler.c"
#undef send_all

struct job jobs[100];
size_t job_count = 0;
pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;

static pthread_mutex_t test_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t test_cond = PTHREAD_COND_INITIALIZER;

static int sending = 0;
static int proceed = 0;

int set_state_locked(int index, enum state state,
                     int code, enum why reason, int sig)
{
    jobs[index].state = state;
    jobs[index].exit_code = code;
    jobs[index].why = reason;
    jobs[index].signal_no = sig;
    return 0;
}

int mock_send_all(int fd, const void *buf, size_t n)
{
    (void)fd;
    (void)buf;
    (void)n;

    pthread_mutex_lock(&test_lock);
    sending = 1;
    pthread_cond_broadcast(&test_cond);

    while (!proceed)
        pthread_cond_wait(&test_cond, &test_lock);

    pthread_mutex_unlock(&test_lock);
    return 0;
}

static void *dispatch_thread(void *arg)
{
    (void)arg;
    scheduler_dispatch();
    return NULL;
}

int main(void)
{
    int sockets[2];
    pthread_t thread;

    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    assert(scheduler_add_worker(sockets[0], 1) >= 0);

    strcpy(jobs[0].id, "T06-1");
    strcpy(jobs[0].cmd, "echo test");

    jobs[0].state = QUEUED;
    jobs[0].priority = 5;
    jobs[0].timeout = 10;
    jobs[0].submitted = time(NULL);
    job_count = 1;

    assert(pthread_create(&thread, NULL,
                          dispatch_thread, NULL) == 0);

    pthread_mutex_lock(&test_lock);

    while (!sending)
        pthread_cond_wait(&test_cond, &test_lock);

    assert(pthread_mutex_trylock(&table_lock) == 0);
    pthread_mutex_unlock(&table_lock);
    puts("PASS: job table accessible during send");

    assert(pthread_mutex_trylock(&workers_lock) == 0);
    pthread_mutex_unlock(&workers_lock);
    puts("PASS: worker table accessible during send");

    proceed = 1;
    pthread_cond_broadcast(&test_cond);
    pthread_mutex_unlock(&test_lock);

    assert(pthread_join(thread, NULL) == 0);

    close(sockets[0]);
    close(sockets[1]);

    puts("ALL LOCKING TESTS PASSED");
    return 0;
}
