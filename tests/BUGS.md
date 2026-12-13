# Bug reports (Team 06, Testing & Load)

Real failures found while testing and reviewing. Status is as of Dec 12.

| # | Where | What happens | Owner | Status |
|---|-------|--------------|-------|--------|
| 1 | Row 1 (tests/rows_1_3_9.sh) | make cannot build: src/worker.c is not on main, src/server.c is not merged | Aziza, Behruz | open |
| 2 | scheduler.c | called set_state_locked(), which did not exist; set_state() with the lock held would deadlock | Nurullo | fixed |
| 3 | scheduler.c | send_all was called while both locks were held, so one slow worker could freeze the server (row 8) | Behruz | fixed |
| 4 | test_scheduler.c | stopped compiling after dispatch was added | Behruz | fixed |
| 5 | job_manager (replay) | apply_line does not read the command from the SUBMIT line, so a queued job runs an empty command after a restart (row 13) | Nurullo | open |
| 6 | job_manager (replay) | RUNNING jobs are not set back to QUEUED after replay (row 13) | Nurullo | open |
| 7 | job struct | cmd[4000] is too small: 4000 characters need 4001 bytes | Nurullo | open |
| 8 | link step | submit_job, job_status, job_cancel, job_output are called but not written | Nurullo | open |
| 9 | server/worker start line | an unflushed start line can stay in the buffer when output goes to a file (row 1) | Behruz, Aziza | check |
| 10 | repo | PROTOCOL.md was deleted from main on Nov 30 by mistake | Ozodbek | restore |
