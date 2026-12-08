#!/bin/bash
# helpers for our test scripts
# usage: source tests/lib.sh

PORT=5000
C="./client 127.0.0.1 $PORT"
PASS=0
FAIL=0

start_all() {
    # old jobs from last run would mess up the ids
    rm -f jobs.log
    rm -rf out

    ./server $PORT > server.out 2>&1 &
    SERVER_PID=$!

    # wait until server is listening (max 3 sec)
    for i in $(seq 30); do
        if (echo > /dev/tcp/127.0.0.1/$PORT) 2>/dev/null; then
            break
        fi
        sleep 0.1
    done

    ./worker 127.0.0.1 $PORT ${1:-1} > worker.out 2>&1 &
    WORKER_PID=$!
    sleep 0.3
}

stop_all() {
    kill $WORKER_PID $SERVER_PID 2>/dev/null
    sleep 0.3
    kill -9 $WORKER_PID $SERVER_PID 2>/dev/null
    wait 2>/dev/null
}

# kill everything when the script ends, even on ctrl+c
trap stop_all EXIT

# check "name" "expected first line" expected_exit command...
# only first line + exit code, same as the grading script
check() {
    name=$1
    want=$2
    want_code=$3
    shift 3

    out=$("$@" 2>/dev/null)
    code=$?
    first=$(echo "$out" | head -n 1)

    if [ "$first" == "$want" ] && [ $code -eq $want_code ]; then
        echo "PASS  $name"
        PASS=$((PASS + 1))
    else
        echo "FAIL  $name   (got '$first' exit $code, want '$want' exit $want_code)"
        FAIL=$((FAIL + 1))
    fi
}
