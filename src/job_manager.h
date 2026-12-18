#ifndef JOB_MANAGER_H
#define JOB_MANAGER_H

#include <pthread.h>
#include <time.h>

#define MAX_JOBS 4096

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
    char cmd[4001];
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

int job_manager_init(void);
void job_manager_shutdown(void);

#endif
