#!/bin/sh
set -euo pipefail

SCRIPT_DIR=$(dirname $(realpath "$0"))
RUNNER="$1"
cd "$SCRIPT_DIR"
RUN_TMP=$(mktemp -d)
ok=true

mkdir -p "$out/bin/compile-test/"

for case_dir in cases/*; do
    if [ -x "$case_dir/run.sh" ]; then
        if ! "$case_dir/run.sh" "$RUNNER"; then
            echo "$case_dir: fail: $?"
            ok=false
        fi
        continue
    fi
    if ! timeout 10 "$RUNNER" "$case_dir/test.c" -S -c -o "$RUN_TMP/test.s"; then
        echo "CC $case_dir/test.c: fail"
        ok=false
        continue
    fi
    if ! timeout 10 "$RUNNER" "$RUN_TMP/test.s" -c -o "$RUN_TMP/test.o"; then
        echo "AS $case_dir/test.c: fail"
        ok=false
        continue
    fi
    if [ -f "$case_dir/golden.log" ]; then
        cp "$case_dir/golden.log" "$out/bin/compile-test/$(basename $case_dir)-$RUNNER-golden.log"
    fi
    if ! $CC -ffloat-store -Wl,-z,noexecstack "$RUN_TMP/test.o" "$SCRIPT_DIR/taccrt.c" "$case_dir/driver.c" -o "$RUN_TMP/driver"; then
        echo "LINK $case_dir/test.c: fail"
        ok=false
        continue
    fi
    mv "$RUN_TMP/driver" "$out/bin/compile-test/$(basename $case_dir)-$RUNNER"
    echo "$case_dir: ok"
done

if ! $ok; then
    echo "FAIL"
    exit 1
fi
echo "PASS"
