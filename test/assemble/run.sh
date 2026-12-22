#!/bin/sh
set -euo pipefail

SCRIPT_DIR=$(dirname $(realpath "$0"))
RUNNER="$1"
cd "$SCRIPT_DIR"
RUN_TMP=$(mktemp -d)
ok=true

if ! [ -d ./"$TACC_TARGET"/cases ]; then
    echo "SKIP assemble/run.sh"
    exit 0
fi

for case_dir in ./"$TACC_TARGET"/cases/*; do
    if [ -x "$case_dir/run.sh" ]; then
        if ! "$case_dir/run.sh" "$RUNNER"; then
            echo "$case_dir: fail: $?"
            ok=false
        fi
        continue
    fi
    if ! timeout 1 "$RUNNER" "$case_dir/test.s" -xassembly -c -o "$RUN_TMP/test.o"; then
        echo "AS $case_dir/test.s: fail"
        ok=false
        continue
    fi
    if ! "$OBJDUMP" -D -r --no-addresses "$RUN_TMP/test.o" | tail -n+3 > "$RUN_TMP/out.log"; then
        echo "OBJDUMP $case_dir/test.o: fail"
        ok=false
        continue
    fi
    if ! diff -q "$RUN_TMP/out.log" "$case_dir/golden.log"; then
        echo "$case_dir/golden.log fail:"
        diff -u "$RUN_TMP/out.log" "$case_dir/golden.log" || true
        ok=false
        continue
    fi
    echo "$case_dir: ok"
done

if ! $ok; then
    echo "FAIL"
    exit 1
fi

echo "PASS"
