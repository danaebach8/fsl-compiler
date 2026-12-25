#!/bin/bash
# run_tests.sh - runs every test in tests/ and prints PASS or FAIL for each one.
#
# tests/good/NAME.fsl  a correct program. fslc must succeed (exit code 0) and write
#                      NAME.fsm, NAME.inputs, NAME.map and NAME.dot exactly like the
#                      NAME.*.expected files. If the fsm simulator is in ~/fsm, the
#                      .fsm and .inputs files are also run on it.
# tests/bad/NAME.fsl   a program with an error. fslc must print exactly the message in
#                      NAME.expected, end with the exit code in NAME.code, and write no files.

pass=0
fail=0
simulator="$HOME/fsm/fsm"

for test in tests/good/*.fsl; do
    name=${test%.fsl}                                  # tests/good/turnstile.fsl -> tests/good/turnstile
    ./fslc "$test" > /dev/null
    code=$?
    ok=1
    if [ $code -ne 0 ]; then
        echo "FAIL  $test: exit code $code, expected 0"
        ok=0
    fi
    for ext in fsm inputs map dot; do
        if ! diff -q "$name.$ext" "$name.$ext.expected" > /dev/null 2>&1; then
            echo "FAIL  $test: $name.$ext is different from $name.$ext.expected"
            ok=0
        fi
    done
    if [ $ok -eq 1 ] && [ -x "$simulator" ]; then
        if ! "$simulator" "$name.fsm" "$name.inputs" | grep -q "finished successfully"; then
            echo "FAIL  $test: the fsm simulator did not finish successfully"
            ok=0
        fi
    fi
    rm -f "$name.fsm" "$name.inputs" "$name.map" "$name.dot"   # clean up what fslc wrote
    if [ $ok -eq 1 ]; then
        echo "PASS  $test"
        pass=$((pass + 1))
    else
        fail=$((fail + 1))
    fi
done

for test in tests/bad/*.fsl; do
    name=${test%.fsl}
    output=$(./fslc "$test")
    code=$?
    ok=1
    if [ "$output" != "$(cat "$name.expected")" ]; then
        echo "FAIL  $test: printed '$output'"
        echo "      expected '$(cat "$name.expected")'"
        ok=0
    fi
    if [ $code -ne "$(cat "$name.code")" ]; then
        echo "FAIL  $test: exit code $code, expected $(cat "$name.code")"
        ok=0
    fi
    if [ -e "$name.fsm" ]; then
        echo "FAIL  $test: wrote $name.fsm even though there was an error"
        ok=0
        rm -f "$name.fsm" "$name.inputs" "$name.map" "$name.dot"
    fi
    if [ $ok -eq 1 ]; then
        echo "PASS  $test"
        pass=$((pass + 1))
    else
        fail=$((fail + 1))
    fi
done

echo
echo "$pass passed, $fail failed"
if [ $fail -ne 0 ]; then
    exit 1
fi
