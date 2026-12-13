#!/bin/bash
# rows 4 and 5: timeout and cancel
# run from the repo root:  bash tests/rows_4_5.sh

source tests/lib.sh

# expected texts. compare with Details 1 rows 4 and 5, fix here if different
T_KILLED="KILLED TIMEOUT"
T_CANCELLED="CANCELLED"
T_ALREADY="ALREADY FINISHED"

make > /dev/null 2>&1
if [ ! -x server ] || [ ! -x worker ] || [ ! -x client ]; then
    echo "FAIL  build: server, worker or client is missing"
    exit 1
fi

start_all 1

echo "--- row 4: timeout"
id=$($C submit "sleep 31" 2)
echo "      got id: $id"
sleep 4
check "row 4 status" "$id $T_KILLED" 0 $C status $id
# the sleep must be dead too, not only the shell around it
check "row 4 no sleep left" "" 1 pgrep -f "sleep 31"

echo "--- row 5: cancel"
id=$($C submit "sleep 31" 60)
echo "      got id: $id"
sleep 1
check "row 5 cancel" "$id $T_CANCELLED" 0 $C cancel $id
sleep 1
check "row 5 status" "$id $T_CANCELLED" 0 $C status $id
check "row 5 cancel again" "$id $T_ALREADY" 1 $C cancel $id
check "row 5 no sleep left" "" 1 pgrep -f "sleep 31"

echo "PASS=$PASS FAIL=$FAIL"
