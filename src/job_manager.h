#ifndef JOB_MANAGER_H
#define JOB_MANAGER_H

#include <pthread.h>
#include <time.h>

enum state {
    QUEUED,
    RUNNING,
    DONE,
    KILLED,
    CANCELLED
};

enum why {
    WHY_NONE,
    WHY_TIMEOUT,
    WHY_SIGNAL
};

struct job {
    char out_path[256]; /* to store the output file path */
    char id[32];
    char cmd[4000];
    int timeout;
    int priority;
    enum state state;
    int exit_code;
    enum why why;
    int signal_no;
    time_t submitted;
    int worker;
};

extern pthread_mutex_t table_lock;

#endif
