#!/bin/bash
# rows 1, 2, 3 and 9 from Details 1 section 5.4
# run from the repo root:  bash tests/rows_1_3_9.sh

source tests/lib.sh

echo "--- row 1: build and start"
make > /dev/null 2>&1
if [ -x server ] && [ -x worker ] && [ -x client ]; then
    echo "PASS  row 1 three programs built"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 1 make did not build server, worker and client"
    FAIL=$((FAIL + 1))
    exit 1
fi

start_all 1
if [ -s server.out ] && [ -s worker.out ]; then
    echo "PASS  row 1 server and worker printed a start line"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 1 no start line (see server.out / worker.out)"
    FAIL=$((FAIL + 1))
fi

echo "--- row 2: simple job"
id=$($C submit "echo hello" 10)
echo "      got id: $id"
sleep 2
check "row 2 status" "$id DONE 0" 0 $C status $id
check "row 2 fetch" "hello" 0 $C fetch $id

echo "--- row 3: exit codes"
a=$($C submit "exit 3" 10)
b=$($C submit "ls /nonexistent" 10)
sleep 2
check "row 3 exit 3" "$a DONE 3" 0 $C status $a
check "row 3 ls" "$b DONE 2" 0 $C status $b
if $C fetch $b | grep -q "No such file"; then
    echo "PASS  row 3 fetch has 'No such file'"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 3 fetch has no 'No such file'"
    FAIL=$((FAIL + 1))
fi

echo "--- row 9: unknown id"
check "row 9 unknown" "T06-99999 UNKNOWN" 2 $C status T06-99999

echo "PASS=$PASS FAIL=$FAIL"
