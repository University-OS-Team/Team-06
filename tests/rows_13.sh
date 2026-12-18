#!/bin/bash
# row 13: crash recovery (Details 2 section 4)
# run from the repo root:  bash tests/rows_13.sh

source tests/lib.sh

make > /dev/null 2>&1
if [ ! -x server ] || [ ! -x worker ] || [ ! -x client ]; then
    echo "FAIL  build: server, worker or client is missing"
    exit 1
fi

start_all 1

A=$($C submit "echo a" 10)
sleep 2
B=$($C submit "sleep 2" 10)
C2=$($C submit "echo c" 10)
sleep 1
echo "      A=$A B=$B C=$C2 (B running, C queued)"

# the crash
kill -9 $SERVER_PID
kill -TERM $WORKER_PID
wait $SERVER_PID $WORKER_PID 2>/dev/null

# restart both, but keep jobs.log and out/ this time (no start_all)
./server $PORT > server.out 2>&1 &
SERVER_PID=$!
for i in $(seq 30); do
    if (echo > /dev/tcp/127.0.0.1/$PORT) 2>/dev/null; then break; fi
    sleep 0.1
done
./worker 127.0.0.1 $PORT 1 > worker.out 2>&1 &
WORKER_PID=$!

sleep 12
check "row 13 A done" "$A DONE 0" 0 $C status $A
check "row 13 B done" "$B DONE 0" 0 $C status $B
check "row 13 C done" "$C2 DONE 0" 0 $C status $C2
check "row 13 fetch A" "a" 0 $C fetch $A
check "row 13 fetch C" "c" 0 $C fetch $C2

D=$($C submit "echo d" 10)
if [[ "$D" == T06-* ]] && [ "$D" != "$A" ] && [ "$D" != "$B" ] && [ "$D" != "$C2" ]; then
    echo "PASS  row 13 new id $D is different from A, B and C"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 13 new id '$D' repeats an old id"
    FAIL=$((FAIL + 1))
fi

echo "PASS=$PASS FAIL=$FAIL"
