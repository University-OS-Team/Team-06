#ifndef RECOVERY_H
#define RECOVERY_H

#include "job_manager.h"

const char* get_status_text(struct job *j);
int set_state_locked(int job_index, enum state new_state, int exit_code, enum why why_reason, int signal_no);
int set_state(int job_index, enum state new_state, int exit_code, enum why why_reason, int signal_no);
void apply_line(const char *line);
void cancel_job(int job_index);
void handle_worker_disconnect(int worker_fd);

#endif
