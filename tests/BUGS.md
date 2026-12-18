# Bug reports (Team 06, Testing & Load)

Real failures found while testing and reviewing. Status as of Dec 18 (final, before upload).

| # | Where | What happens | Owner | Status |
|---|-------|--------------|-------|--------|
| 1 | Row 1 (tests/rows_1_3_9.sh) | make cannot build: src/worker.c is not on main, src/server.c is not merged | Aziza, Behruz | fixed Dec 18 (PR #83, #79) |
| 2 | scheduler.c | called set_state_locked(), which did not exist; set_state() with the lock held would deadlock | Nurullo | fixed (82b2230) |
| 3 | scheduler.c | send_all was called while both locks were held, so one slow worker could freeze the server (row 8) | Behruz | fixed (1577a89) |
| 4 | test_scheduler.c | stopped compiling after dispatch was added | Behruz | fixed (bfd355d) |
| 5 | job_manager (replay) | apply_line does not read the command from the SUBMIT line, so a queued job runs an empty command after a restart (row 13) | Nurullo | fixed (ac2d60e) |
| 6 | job_manager (replay) | RUNNING jobs are not set back to QUEUED after replay (row 13) | Nurullo | fixed (ac2d60e) |
| 7 | job struct | cmd[4000] is too small: 4000 characters need 4001 bytes | Nurullo | fixed (ac2d60e) |
| 8 | link step | submit_job, job_status, job_cancel, job_output are called but not written | Nurullo | fixed (ac2d60e, job_manager.c) |
| 9 | server/worker start line | an unflushed start line can stay in the buffer when output goes to a file (row 1) | Behruz, Aziza | fixed: both call fflush(stdout) |
| 10 | repo | PROTOCOL.md was deleted from main on Nov 30 by mistake | Ozodbek | fixed (PR #84) |

## Final test run (Dec 18, Ubuntu)

`bash tests/run_all.sh` runs rows 1–13; all scripts pass, three runs in a row.
Extra checks done by hand: two workers at once, a worker killed mid-job (job goes back to QUEUED and finishes on the other worker),
60 mixed jobs with the server killed with kill -9 twice (60/60 finished, no lost or duplicated ids, no zombies).
