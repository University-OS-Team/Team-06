#include <assert.h>
#include <stdio.h>
#include "policy.h"

int main(void)
{
    struct job jobs[3] = {0};
    const time_t now = 1000;

    jobs[0] = (struct job){.state = QUEUED, .priority = 2, .submitted = 999};
    jobs[1] = (struct job){.state = QUEUED, .priority = 5, .submitted = 1000};
    jobs[2] = (struct job){.state = QUEUED, .priority = 8, .submitted = 1000};
    assert(policy_next_at(jobs, 3, now) == &jobs[2]);
    puts("PASS: highest priority first");

    jobs[0].submitted = 930;
    assert(policy_next_at(jobs, 3, now) == &jobs[0]);
    puts("PASS: aging promotes old low-priority job");

    jobs[0].priority = 0;
    jobs[0].submitted = 911;
    jobs[1].priority = 9;
    assert(policy_next_at(jobs, 3, now) == &jobs[1]);
    jobs[0].submitted = 910;
    assert(policy_next_at(jobs, 3, now) == &jobs[0]);
    puts("PASS: aging threshold and oldest wins ties");

    jobs[0].submitted = 1000;
    jobs[0].priority = 9;
    jobs[1].submitted = 900;
    assert(policy_next_at(jobs, 3, now) == &jobs[1]);
    jobs[0].submitted = 800;
    assert(policy_next_at(jobs, 3, now) == &jobs[0]);
    puts("PASS: effective priority capped at 9");

    jobs[0].state = RUNNING;
    jobs[1].state = DONE;
    assert(policy_next_at(jobs, 3, now) == &jobs[2]);
    jobs[2].state = CANCELLED;
    assert(policy_next_at(jobs, 3, now) == NULL);
    jobs[2].state = KILLED;
    assert(policy_next_at(jobs, 3, now) == NULL);
    puts("PASS: only queued jobs eligible");

    assert(policy_next_at(NULL, 3, now) == NULL);
    assert(policy_next_at(jobs, 0, now) == NULL);
    puts("PASS: null and empty table");

    jobs[0] = (struct job){.state = QUEUED, .priority = 0, .submitted = 1100};
    jobs[1] = (struct job){.state = QUEUED, .priority = 1, .submitted = 1000};
    assert(policy_next_at(jobs, 3, now) == &jobs[1]);
    puts("PASS: future timestamp does not add aging");

    jobs[0] = jobs[1];
    assert(policy_next_at(jobs, 3, now) == &jobs[0]);
    puts("PASS: identical timestamps preserve table order");
    time_t current = time(NULL);

    jobs[0] = (struct job){
        .id = "T06-1",
        .state = QUEUED,
        .priority = 1,
        .submitted = current
    };

    jobs[1] = (struct job){
        .id = "T06-2",
        .state = QUEUED,
        .priority = 1,
        .submitted = current
    };

    assert(policy_next(jobs, 3) == &jobs[0]);
    puts("PASS: original public API");
    puts("All priority-with-aging tests passed!");
    return 0;
}
