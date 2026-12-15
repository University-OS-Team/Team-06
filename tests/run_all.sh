#!/bin/bash
# run_all.sh - runs every rows_*.sh script and prints a small table.
# usage: bash tests/run_all.sh

cd "$(dirname "$0")/.."
mkdir -p tests/logs

total=0
bad=0

echo "script                      result   fails"
echo "-----------------------------------------"

for t in tests/rows_*.sh; do
    [ -f "$t" ] || continue
    name=$(basename "$t" .sh)
    total=$((total + 1))

    bash "$t" > "tests/logs/$name.log" 2>&1
    code=$?
    fails=$(grep -c '^FAIL' "tests/logs/$name.log")

    # a script fails if it exits non-zero OR printed any FAIL line
    if [ "$code" -ne 0 ] || [ "$fails" -gt 0 ]; then
        result=FAIL
        bad=$((bad + 1))
    else
        result=PASS
    fi

    printf "%-27s %-8s %s\n" "$name" "$result" "$fails"
done

echo "-----------------------------------------"
echo "$((total - bad)) of $total scripts passed"
echo "details are in tests/logs/"

[ "$bad" -eq 0 ]
