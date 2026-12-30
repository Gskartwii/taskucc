#!/bin/sh

t=$1

cat $t

set -x

if ! tasku-gcc -S -c "$t" -I@includes@ -o "$t.s"
then
    exit 1
fi

if ! tasku-gcc -c "$t.s" -o "$t.o"
then
    exit 1
fi

if ! "$CC" "$t.o" -o "$t.bin"
then
    exit 1
fi

if ! "$t.bin" > "$t.output" 2>&1
then
    exit 1
fi

if ! diff -u "$t.expected" "$t.output"
then
    exit 1
fi
