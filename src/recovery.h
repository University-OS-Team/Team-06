#ifndef RECOVERY_H
#define RECOVERY_H
#include "job_manager.h"

void recovery_init(void);
int set_state(int job_index, enum state new_state, int exit_code, enum why why_reason, int signal_no);
void apply_line(const char *line);
const char* get_status_text(struct job *j);

#endif
