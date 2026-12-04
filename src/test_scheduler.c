#include <stdio.h>
#include "scheduler.h"

int main(void)
{
    scheduler_add_worker(5, 1);
    scheduler_add_worker(6, 3);

    scheduler_print_workers();

    return 0;
}
