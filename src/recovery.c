#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include "recovery.h"
#include "journal.h"

extern int jfd; 
extern struct job jobs[]; 
extern size_t job_count; 

// ---------------------------------------------------------
// THE ONLY DOOR TO CHANGE A STATE (Ticket 3)
// ---------------------------------------------------------
int set_state(int job_index, enum state new_state, int exit_code, enum why why_reason, int signal_no) {
    char line[JOURNAL_LINE];
    
    // 1. Format the line. Example: STATE T06-1 2 0 0 0
    snprintf(line, sizeof(line), "STATE %s %d %d %d %d", 
             jobs[job_index].id, new_state, exit_code, why_reason, signal_no);

    // 2. Write to journal FIRST (while holding the lock)
    pthread_mutex_lock(&table_lock);
    if (journal_append(jfd, line) != 0) {
        pthread_mutex_unlock(&table_lock);
        return -1; // Failed to write to disk, do not change memory!
    }

    // 3. Change memory
    jobs[job_index].state = new_state;
    jobs[job_index].exit_code = exit_code;
    jobs[job_index].why = why_reason;
    jobs[job_index].signal_no = signal_no;
    pthread_mutex_unlock(&table_lock);

    return 0;
}

// ---------------------------------------------------------
// APPLY A LINE AT STARTUP (Ticket 8)
// ---------------------------------------------------------
// ---------------------------------------------------------
// APPLY A LINE AT STARTUP (Ticket 8)
// ---------------------------------------------------------
void apply_line(const char *line) {
    char type[16];
    char id[32];

    // 1. Read just the first word to find out what kind of line it is
    if (sscanf(line, "%15s", type) != 1) {
        return; // Empty or broken line
    }

    if (strcmp(type, "SUBMIT") == 0) {
        int timeout, priority;
        // 2. Parse the SUBMIT line (skip the first word using %*s)
        if (sscanf(line, "%*s %31s %d %d", id, &timeout, &priority) == 3) {
            strcpy(jobs[job_count].id, id);
            jobs[job_count].timeout = timeout;
            jobs[job_count].priority = priority;
            jobs[job_count].state = QUEUED;
            job_count++;
            printf("Applied SUBMIT for %s\n", id);
        }
    } 
    else if (strcmp(type, "STATE") == 0) {
        int st, code, why, sig;
        // 3. Parse the STATE line (skip the first word using %*s)
        if (sscanf(line, "%*s %31s %d %d %d %d", id, &st, &code, &why, &sig) == 5) {
            for (size_t i = 0; i < job_count; i++) {
                if (strcmp(jobs[i].id, id) == 0) {
                    jobs[i].state = st;
                    jobs[i].exit_code = code;
                    jobs[i].why = why;
                    jobs[i].signal_no = sig;
                    printf("Applied STATE for %s (new state: %d)\n", id, st);
                    break;
                }
            }
        }
    }
}
