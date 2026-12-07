#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "journal.h"
#include "recovery.h"

// Mock the global variables your team will use
struct job jobs[100];
size_t job_count = 0;
pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;
int jfd = -1;

int main() {
    // 1. CLEAN UP OLD FILES
    remove("jobs.log");
    
    // 2. SIMULATE A FRESH START
    printf("--- Starting Server (Fresh) ---\n");
    jfd = journal_open("jobs.log");
    
    // Manually add a job to memory to simulate what the server does
    strcpy(jobs[0].id, "T06-1");
    strcpy(jobs[0].cmd, "echo hello");
    jobs[0].state = QUEUED;
    job_count = 1;
    
    // Write the SUBMIT line to the journal
    journal_append(jfd, "SUBMIT T06-1 10 0 echo hello");
    
    // 3. SIMULATE JOB COMPLETION
    printf("--- Job Finishes ---\n");
    set_state(0, DONE, 0, WHY_NONE, 0);
    printf("Job 0 state in memory: %d (Should be 2 for DONE)\n", jobs[0].state);
    
    // 4. SIMULATE SERVER CRASH (Close journal without saving memory)
    close(jfd);
    printf("--- Server CRASHED (kill -9) ---\n");
    
    // Wipe memory to prove we can rebuild from the journal
    memset(jobs, 0, sizeof(jobs));
    job_count = 0;
    
    // 5. SIMULATE SERVER RESTART
    printf("--- Server Restarting ---\n");
    int r = journal_read_open("jobs.log");
    char line[JOURNAL_LINE];
    
    // Replay the journal
    while (journal_next(r, line, sizeof line) == 1) {
        printf("Replaying: %s\n", line);
        apply_line(line);
    }
    journal_read_close(r);
    
    // 6. VERIFY
    printf("--- Verification ---\n");
    if (job_count == 1 && strcmp(jobs[0].id, "T06-1") == 0 && jobs[0].state == DONE) {
        printf("✅ SUCCESS: The job survived the crash and is marked as DONE!\n");
    } else {
        printf("❌ FAILURE: The job was lost or the state is wrong.\n");
    }

    return 0;
}
