#!/bin/bash
# rows 10, 11 and 12: no zombies, no descriptor leaks, SIGTERM
# run from the repo root:  bash tests/rows_10_12.sh   (Linux only, uses /proc)

source tests/lib.sh

make > /dev/null 2>&1
if [ ! -x server ] || [ ! -x worker ] || [ ! -x client ]; then
    echo "FAIL  build: server, worker or client is missing"
    exit 1
fi

start_all 1

echo "--- row 11: no descriptor leaks"
s_before=$(ls /proc/$SERVER_PID/fd | wc -l)
w_before=$(ls /proc/$WORKER_PID/fd | wc -l)
for i in $(seq 100); do
    $C submit "echo hi" 10 > /dev/null
done
last=$($C submit "echo last" 10)
for i in $(seq 40); do
    st=$($C status $last)
    if [ "$st" == "$last DONE 0" ]; then break; fi
    sleep 0.5
done
sleep 1
s_after=$(ls /proc/$SERVER_PID/fd | wc -l)
w_after=$(ls /proc/$WORKER_PID/fd | wc -l)
if [ $s_before -eq $s_after ] && [ $w_before -eq $w_after ]; then
    echo "PASS  row 11 server $s_before -> $s_after, worker $w_before -> $w_after"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 11 server $s_before -> $s_after, worker $w_before -> $w_after"
    FAIL=$((FAIL + 1))
fi

echo "--- row 10: no zombies"
z=$(ps -o stat= --ppid $WORKER_PID | grep -c Z)
if [ $z -eq 0 ]; then
    echo "PASS  row 10 no zombie children of the worker"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 10 $z zombies"
    FAIL=$((FAIL + 1))
fi

echo "--- row 12: SIGTERM"
id=$($C submit "sleep 30" 60)
sleep 1
kill -TERM $WORKER_PID
sleep 2
check "row 12 status" "$id KILLED SIGNAL 9" 0 $C status $id
check "row 12 no sleep left" "" 1 pgrep -xf "sleep 30"
if kill -0 $WORKER_PID 2>/dev/null; then
    echo "FAIL  row 12 worker still running after SIGTERM"
    FAIL=$((FAIL + 1))
else
    echo "PASS  row 12 worker exited"
    PASS=$((PASS + 1))
fi

kill -TERM $SERVER_PID
for i in $(seq 20); do
    if ! kill -0 $SERVER_PID 2>/dev/null; then break; fi
    sleep 0.1
done
if kill -0 $SERVER_PID 2>/dev/null; then
    echo "FAIL  row 12 server did not exit within 2 s"
    FAIL=$((FAIL + 1))
else
    echo "PASS  row 12 server exited within 2 s"
    PASS=$((PASS + 1))
fi

./server $PORT > server2.out 2>&1 &
SERVER_PID=$!
sleep 0.5
if kill -0 $SERVER_PID 2>/dev/null && ! grep -q "Address already in use" server2.out; then
    echo "PASS  row 12 new server started on the same port"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 12 new server did not start: $(head -1 server2.out)"
    FAIL=$((FAIL + 1))
fi
rm -f server2.out

echo "PASS=$PASS FAIL=$FAIL"
