#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "worker_result.h"

int main(void)
{
    WorkerResult r;

    assert(parse_worker_result(
        "RESULT T06-1 DONE 0 6", &r) == 0);
    assert(r.state == DONE);
    assert(r.exit_code == 0);
    assert(r.output_len == 6);
    assert(strcmp(r.id, "T06-1") == 0);
    puts("PASS: DONE result");

    assert(parse_worker_result(
        "RESULT T06-2 KILLED TIMEOUT 0", &r) == 0);
    assert(r.state == KILLED);
    assert(r.reason == WHY_TIMEOUT);
    puts("PASS: TIMEOUT result");

    assert(parse_worker_result(
        "RESULT T06-3 KILLED SIGNAL 9 0", &r) == 0);
    assert(r.state == KILLED);
    assert(r.reason == WHY_SIGNAL);
    assert(r.signal_no == 9);
    puts("PASS: SIGNAL result");

    assert(parse_worker_result(
        "RESULT T06-4 CANCELLED 0", &r) == 0);
    assert(r.state == CANCELLED);
    puts("PASS: CANCELLED result");

    assert(parse_worker_result(
        "RESULT T06-1 DONE 0 65536", &r) == 0);
    puts("PASS: maximum output length");

    assert(parse_worker_result(
        "RESULT T06-1 DONE 0 65537", &r) == -1);
    puts("PASS: oversized output rejected");

    assert(parse_worker_result(
        "RESULT T06-1 DONE 0 -1", &r) == -1);
    puts("PASS: negative length rejected");

    assert(parse_worker_result(
        "RESULT T06-1 UNKNOWN 0", &r) == -1);
    puts("PASS: invalid status rejected");

    assert(parse_worker_result(
        "RESULT T06-1 DONE", &r) == -1);
    puts("PASS: incomplete result rejected");

    assert(parse_worker_result(
        "RESULT T06-1 DONE abc 0", &r) == -1);
    puts("PASS: invalid exit code rejected");

    puts("ALL RESULT PARSER TESTS PASSED");

    return 0;
}
