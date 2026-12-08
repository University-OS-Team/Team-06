#include <stdio.h>
#include <pthread.h>
#include "scheduler.h"

static Worker workers[MAX_WORKERS];
static int worker_count = 0;

static pthread_mutex_t workers_lock = PTHREAD_MUTEX_INITIALIZER;

int scheduler_add_worker(int fd, int k)
{
    if (fd < 0 || k <= 0)
        return -1;

    pthread_mutex_lock(&workers_lock);

    if (worker_count >= MAX_WORKERS) {
        pthread_mutex_unlock(&workers_lock);
        return -1;
    }

    for (int i = 0; i < worker_count; i++) {
        if (workers[i].fd == fd && workers[i].alive) {
            pthread_mutex_unlock(&workers_lock);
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

    pthread_mutex_unlock(&workers_lock);

    return id;
}

int scheduler_release_slot(int worker_id)
{
    pthread_mutex_lock(&workers_lock);
    if (worker_id < 0 || worker_id >= worker_count ||
        !workers[worker_id].alive ||
        workers[worker_id].free_slots >= workers[worker_id].k) {
        pthread_mutex_unlock(&workers_lock);
        return -1;
    }
    workers[worker_id].free_slots++;
    pthread_mutex_unlock(&workers_lock);
    return 0;
}

void scheduler_print_workers(void)
{
    pthread_mutex_lock(&workers_lock);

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

    pthread_mutex_unlock(&workers_lock);
}
