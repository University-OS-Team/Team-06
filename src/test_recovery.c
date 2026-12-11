#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <pthread.h>
#include <unistd.h>
#include "journal.h"
#include "recovery.h"

// Mock the global variables your team uses
struct job jobs[100];
size_t job_count = 0;
pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;
int jfd = -1;

// --- Thread simulation ---
// 1. Simulating the Scheduler: It locks the table, then calls set_state_locked()
void *scheduler_thread(void *arg) {
    printf("[Scheduler] Locking table to pick a job...\n");
    pthread_mutex_lock(&table_lock);
    
    printf("[Scheduler] Table locked. Calling set_state_locked()...\n");
    // Simulate marking job 0 as RUNNING (enum value 1)
    int result = set_state_locked(0, RUNNING, 0, WHY_NONE, 0);
    
    if (result == 0) {
        printf("[Scheduler] Successfully set job 0 to RUNNING.\n");
    } else {
        printf("[Scheduler] Failed to set job 0 to RUNNING.\n");
    }
    
    // Simulate some work while holding the lock
    usleep(200000); // 0.2 seconds
    
    pthread_mutex_unlock(&table_lock);
    printf("[Scheduler] Unlocked table.\n");
    return NULL;
}

// 2. Simulating a Worker reporting a job is done: Uses regular set_state()
void *worker_thread(void *arg) {
    usleep(50000); // Let the scheduler grab the lock first
    printf("[Worker] Job finished! Calling set_state()...\n");
    
    // This will BLOCK until the scheduler unlocks, proving our lock works
    int result = set_state(0, DONE, 0, WHY_NONE, 0); 
    
    if (result == 0) {
        printf("[Worker] Successfully set job 0 to DONE.\n");
    } else {
        printf("[Worker] Failed to set job 0 to DONE.\n");
    }
    return NULL;
}

int main() {
    // 1. CLEAN UP OLD FILES
    remove("jobs.log");
    
    printf("--- Starting Server (Fresh) ---\n");
    jfd = journal_open("jobs.log");
    
    // Manually add a job to memory
    strcpy(jobs[0].id, "T06-1");
    strcpy(jobs[0].cmd, "echo hello");
    jobs[0].state = QUEUED;
    job_count = 1;
    
    // Write the SUBMIT line to the journal
    journal_append(jfd, "SUBMIT T06-1 10 0 echo hello");
    
    // 2. TEST CONCURRENCY (The Deadlock Fix)
    printf("\n--- Testing Concurrency ---\n");
    pthread_t sched_t, work_t;
    
    // Start both threads at the same time
    pthread_create(&sched_t, NULL, scheduler_thread, NULL);
    pthread_create(&work_t, NULL, worker_thread, NULL);
    
    // Wait for both to finish
    pthread_join(sched_t, NULL);
    pthread_join(work_t, NULL);
    
    // 3. SIMULATE CRASH AND RESTART
    close(jfd);
    printf("\n--- Server CRASHED (kill -9) ---\n");
    
    // Wipe memory
    memset(jobs, 0, sizeof(jobs));
    job_count = 0;
    
    printf("--- Server Restarting ---\n");
    int r = journal_read_open("jobs.log");
    char line[JOURNAL_LINE];
    
    // Replay the journal
    while (journal_next(r, line, sizeof line) == 1) {
        printf("Replaying: %s\n", line);
        apply_line(line);
    }
    journal_read_close(r);
    
    // 4. VERIFY
    printf("\n--- Verification ---\n");
    if (job_count == 1 && strcmp(jobs[0].id, "T06-1") == 0 && jobs[0].state == DONE) {
        printf("✅ SUCCESS: No deadlocks! Job survived crash and is marked as DONE (2)!\n");
    } else {
        printf("❌ FAILURE: Deadlock occurred, or state is wrong. State is: %d\n", jobs[0].state);
    }

    return 0;
}
