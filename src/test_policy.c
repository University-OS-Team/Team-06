#include <stdio.h>
#include <assert.h>
#include "policy.h"

int main(void)
{
    struct job jobs[3] = {0};

    /* Job A arrived first */
    jobs[0].state = QUEUED;
    jobs[0].submitted = 100;

    /* Job B arrived second */
    jobs[1].state = QUEUED;
    jobs[1].submitted = 200;

    /* Job C arrived third */
    jobs[2].state = QUEUED;
    jobs[2].submitted = 300;

    /* Test 1: Oldest job */
    assert(policy_next(jobs, 3) == &jobs[0]);
    printf("Test 1 passed: Job A selected\n");

    /* Test 2: Job A is running */
    jobs[0].state = RUNNING;

    assert(policy_next(jobs, 3) == &jobs[1]);
    printf("Test 2 passed: Job B selected\n");

    /* Test 3: No queued jobs */
    jobs[1].state = DONE;
    jobs[2].state = DONE;

    assert(policy_next(jobs, 3) == NULL);
    printf("Test 3 passed: NULL returned\n");

    /* Test 4: Empty job table */
    assert(policy_next(jobs, 0) == NULL);
    printf("Test 4 passed: Empty table\n");

    printf("\nAll FIFO tests passed!\n");

    return 0;
}
