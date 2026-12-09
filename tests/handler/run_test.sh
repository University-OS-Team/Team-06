#!/bin/bash
# Tests the client and the request handler together, WITHOUT the real server.
# job_stub.c is a fake job manager; test_server.c is a tiny server around handle_client.
# Run from anywhere:  bash tests/handler/run_test.sh
cd "$(dirname "$0")/../.." || exit 1          # the repo root
B=$(mktemp -d); PORT=5077; FAILS=0

gcc -Wall -pthread -Isrc tests/handler/test_server.c tests/handler/job_stub.c \
    src/client_handler.c src/protocol.c -o "$B/ts" || { echo "server build FAILED"; exit 1; }
gcc -Wall -pthread src/client.c src/protocol.c -o "$B/cl" || { echo "client build FAILED"; exit 1; }

"$B/ts" $PORT & SP=$!
trap 'kill $SP 2>/dev/null; rm -rf "$B"' EXIT
sleep 1
C="$B/cl 127.0.0.1 $PORT"

check() {   # check "name" "expected" "actual"
    if [ "$2" == "$3" ]; then echo "PASS  $1"; else echo "FAIL  $1"; echo "      expected: [$2]"; echo "      got:      [$3]"; FAILS=$((FAILS+1)); fi
}
raw() {     # raw "line"  -> the server's first answer line
    exec 3<>/dev/tcp/127.0.0.1/$PORT; printf "$1" >&3; local a; read -t 2 a <&3; exec 3>&-; echo "${a%$'\r'}"
}

echo "--- submit, status, fetch (row 2)"
id1=$($C submit "echo hello" 10); check "submit prints the id alone, exit 0" "T06-1|0" "$id1|$?"
check "status" "T06-1 DONE 0" "$($C status $id1)"
check "fetch prints the output, nothing added" "echo hello" "$($C fetch $id1)"

echo "--- a queued job: status, fetch, cancel"
id2=$($C submit "sleep 30" 60)
check "status of a queued job" "$id2 QUEUED" "$($C status $id2)"
out=$($C fetch $id2 2>"$B/err"); code=$?
check "fetch of an unfinished job: nothing on stdout" "" "$out"
check "fetch of an unfinished job: stderr and exit 1" "$id2 NOT FINISHED|1" "$(cat $B/err)|$code"
check "cancel of a queued job" "$id2 CANCELLED" "$($C cancel $id2)"
$C cancel $id1 >"$B/o"; code=$?
check "cancel of a finished job: ALREADY FINISHED, exit 1" "$id1 ALREADY FINISHED|1" "$(cat $B/o)|$code"

echo "--- unknown id, every verb (row 9)"
for v in status cancel fetch; do
    out=$($C $v T06-99999); code=$?
    check "$v T06-99999: UNKNOWN, exit 2" "T06-99999 UNKNOWN|2" "$out|$code"
done

echo "--- refused numbers and bad requests"
for args in "0 0" "10 12" "10 -1"; do
    set -- $args
    $C submit "echo x" $1 $2 >/dev/null 2>"$B/err"; code=$?
    check "submit timeout=$1 priority=$2 gets ERR, exit 1" "ERR|1" "$(cut -c1-3 $B/err)|$code"
done
check "text instead of numbers"     "ERR" "$(raw 'SUBMIT abc 0 echo x\n' | cut -c1-3)"
check "no command"                  "ERR" "$(raw 'SUBMIT 10 0\n' | cut -c1-3)"
check "STATUS without an id"        "ERR" "$(raw 'STATUS\n' | cut -c1-3)"
check "unknown request"             "ERR" "$(raw 'HELLO 1x\n' | cut -c1-3)"
check "command over 4000 bytes"     "ERR" "$(raw "SUBMIT 10 0 $(head -c 4001 /dev/zero | tr '\0' x)\n" | cut -c1-3)"

echo "--- a client dies in the middle of a submit: no job is created (step 6)"
a=$($C submit "echo a" 10)
exec 3<>/dev/tcp/127.0.0.1/$PORT; printf 'SUBMIT 10 0 ech' >&3; exec 3>&-
sleep 0.5
b=$($C submit "echo b" 10)
check "the next id follows without a gap" "T06-$((${a#T06-}+1))" "$b"

echo "--- a silent client blocks only its own thread (row 8)"
exec 4<>/dev/tcp/127.0.0.1/$PORT                # connects and says nothing
s=$(date +%s%N); idq=$($C submit "echo x" 10); e=$(date +%s%N)
ms=$(( (e-s)/1000000 ))
if [ -n "$idq" ] && [ $ms -lt 2000 ]; then echo "PASS  submit got its id in $ms ms while another client was silent"; else echo "FAIL  submit took $ms ms"; FAILS=$((FAILS+1)); fi
exec 4>&-

echo "--- eight clients at the same time (row 7)"
for i in 1 2 3 4 5 6 7 8; do $C submit "sleep 2" 10 > "$B/id$i" & done; wait ${!} 2>/dev/null; sleep 1
check "eight different ids" "8" "$(cat $B/id? | sort -u | wc -l)"

echo "--- no leaked descriptors after 100 jobs (row 11)"
sleep 1; before=$(ls /proc/$SP/fd | wc -l)
for i in $(seq 100); do $C submit "echo hi" 10 >/dev/null; done
sleep 1; after=$(ls /proc/$SP/fd | wc -l)
check "descriptor count before and after" "$before" "$after"

echo
if [ $FAILS -eq 0 ]; then echo "ALL CHECKS PASSED"; else echo "$FAILS CHECK(S) FAILED"; fi
exit $FAILS
