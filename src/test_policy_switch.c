#include <assert.h>
#include <stdio.h>
#include "policy.h"

int main(void)
{
    time_t now = time(NULL);

    struct job jobs[3] = {
        {
            .id = "T06-1",
            .state = QUEUED,
            .priority = 0,
            .submitted = now - 2
        },
        {
            .id = "T06-2",
            .state = QUEUED,
            .priority = 3,
            .submitted = now - 1
        },
        {
            .id = "T06-3",
            .state = QUEUED,
            .priority = 9,
            .submitted = now
        }
    };

    assert(policy_get() == POLICY_PRIORITY_AGING);
    puts("PASS: default priority policy");

    policy_set(POLICY_FIFO);
    assert(policy_get() == POLICY_FIFO);
    assert(policy_next(jobs, 3) == &jobs[0]);
    puts("PASS: FIFO selects oldest job");

    policy_set(POLICY_PRIORITY_AGING);
    assert(policy_next(jobs, 3) == &jobs[2]);
    puts("PASS: priority overtakes older jobs");

    jobs[0].submitted = now - 9 * AGE_STEP;
    assert(policy_next(jobs, 3) == &jobs[0]);
    puts("PASS: aging prevents starvation");

    policy_set(POLICY_FIFO);
    jobs[0].state = RUNNING;
    assert(policy_next(jobs, 3) == &jobs[1]);
    puts("PASS: FIFO ignores running jobs");

    jobs[1].state = DONE;
    jobs[2].state = CANCELLED;
    assert(policy_next(jobs, 3) == NULL);
    puts("PASS: FIFO returns NULL without queued jobs");

    assert(policy_fifo(NULL, 3) == NULL);
    assert(policy_fifo(jobs, 0) == NULL);
    puts("PASS: FIFO handles null and empty tables");

    policy_set((SchedulingPolicy)99);
    assert(policy_get() == POLICY_FIFO);
    puts("PASS: invalid policy rejected");

    policy_set(POLICY_PRIORITY_AGING);
    assert(policy_get() == POLICY_PRIORITY_AGING);
    puts("PASS: switching back to priority");

    puts("ALL POLICY SWITCH TESTS PASSED");

    return 0;
}
