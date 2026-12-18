#!/bin/bash
# rows 6, 7 and 8: K=1 limit, eight clients, silent client
# run from the repo root:  bash tests/rows_6_8.sh

source tests/lib.sh

make > /dev/null 2>&1
if [ ! -x server ] || [ ! -x worker ] || [ ! -x client ]; then
    echo "FAIL  build: server, worker or client is missing"
    exit 1
fi

start_all 1

echo "--- row 6: K = 1 limit"
a=$($C submit "sleep 3" 10)
b=$($C submit "sleep 3" 10)
c=$($C submit "sleep 3" 10)
most=0
for i in $(seq 24); do
    n=$(pgrep -xfc "sleep 3")
    if [ $n -gt $most ]; then most=$n; fi
    sleep 0.5
done
if [ $most -le 1 ]; then
    echo "PASS  row 6 never more than 1 running (max $most)"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 6 $most jobs ran at the same time"
    FAIL=$((FAIL + 1))
fi
check "row 6 job 1" "$a DONE 0" 0 $C status $a
check "row 6 job 2" "$b DONE 0" 0 $C status $b
check "row 6 job 3" "$c DONE 0" 0 $C status $c

echo "--- row 7: eight clients"
rm -f /tmp/t06_id_*
pids=""
start=$(date +%s)
for i in $(seq 8); do
    $C submit "sleep 2" 10 > /tmp/t06_id_$i &
    pids="$pids $!"
done
wait $pids          # only the clients, not the server and worker
took=$(( $(date +%s) - start ))
ids=$(cat /tmp/t06_id_* | sort -u | grep -c "T06-")
if [ $ids -eq 8 ] && [ $took -le 2 ]; then
    echo "PASS  row 7 eight different ids in ${took}s"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 7 got $ids different ids in ${took}s"
    FAIL=$((FAIL + 1))
fi
sleep 25
for i in $(seq 8); do
    id=$(cat /tmp/t06_id_$i)
    check "row 7 $id" "$id DONE 0" 0 $C status $id
done
rm -f /tmp/t06_id_*

echo "--- row 8: silent client"
# nc connects and types nothing for 5 seconds
sleep 5 | nc 127.0.0.1 $PORT > /dev/null &
NC_PID=$!
sleep 0.5
start=$(date +%s)
id=$(timeout 3 $C submit "echo x" 10)
took=$(( $(date +%s) - start ))
if [[ "$id" == T06-* ]] && [ $took -le 2 ]; then
    echo "PASS  row 8 submit got $id in ${took}s"
    PASS=$((PASS + 1))
else
    echo "FAIL  row 8 submit got '$id' in ${took}s"
    FAIL=$((FAIL + 1))
fi
kill $NC_PID 2>/dev/null

echo "PASS=$PASS FAIL=$FAIL"
