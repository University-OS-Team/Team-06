#ifndef SCHEDULER_H
#define SCHEDULER_H

#define MAX_WORKERS 128

typedef struct {
    int fd;
    int k;
    int free_slots;
    int alive;
} Worker;

int scheduler_add_worker(int fd, int k);
void scheduler_print_workers(void);

#endif
