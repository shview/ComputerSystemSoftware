#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
src=$tmp/code
mkdir "$src"
tar -C "$here/.." --exclude=bin --exclude=obj -cf - . | tar -C "$src" -xf -
cd "$src"
cp tests/challenge1.h kern/schedule/
sed -i '/^#include <default_sched.h>/a #include "challenge1.h"' kern/schedule/sched.c
sed -i '/sched_class->init(rq);/a\    challenge1_check();' kern/schedule/sched.c

for policy in fifo sjf; do
    make clean >/dev/null
    if ! make -j8 LAB6_SCHED="$policy" > "$tmp/build.log" 2>&1; then
        cat "$tmp/build.log"
        exit 1
    fi
    status=0
    timeout 7s make qemu LAB6_SCHED="$policy" < /dev/null > "$tmp/run.log" 2>&1 || status=$?
    cat "$tmp/run.log"
    [[ "$status" == 0 || "$status" == 124 ]]
    grep -Fq "[Challenge 1] scheduler case matrix PASS" "$tmp/run.log"
    grep -Fq "hello pass." "$tmp/run.log"
    grep -Fq "init check memory pass." "$tmp/run.log"
    if grep -Eq 'kernel panic|assertion failed' "$tmp/run.log"; then
        exit 1
    fi
done
