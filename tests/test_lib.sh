#!/bin/bash
# quick test for lib.sh, no server needed

source tests/lib.sh

check "first line only" "a" 0 printf 'a\nb\n'
check "exit code" "" 1 false
check "stderr ignored" "ok" 0 bash -c 'echo ok; echo err >&2'

# this one should FAIL, just to see that check() catches it
check "should fail" "x" 0 echo y

# client with no server -> exit 3
if [ -f ./client ]; then
    check "no server" "" 3 $C status T06-1
fi

echo "PASS=$PASS FAIL=$FAIL (1 fail is expected)"
