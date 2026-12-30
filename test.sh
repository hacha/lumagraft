#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 hacha
# Build the host simulator and run every script in app/tests (or the ones named), judged by the exit code: 0 passed,
# 1 an expectation failed, 2 the script itself is wrong (an unknown command or name: the run stops there).
# Usage: ./test.sh [--ub] [name ...]      e.g. ./test.sh keys undo
#   --ub   built with tools/cc-ub.sh: it also ends where a script goes over the end of an array or an int (ERROR)
set -e
cd "$(dirname "$0")"
if [ "$1" = --ub ]; then
    shift
    CC="$PWD/tools/cc-ub.sh"
    export CC
fi
./build.sh --host >/dev/null
set +e
OUT=app/build/host
fails=0
if [ $# -eq 0 ]; then
    set -- $(ls app/tests/*.txt | sed 's|.*/||; s|\.txt$||')
fi
for t in "$@"; do
    log=$("$OUT/lumagraft_host" "app/tests/$t.txt" "$OUT" 2>&1)
    rc=$?
    oks=$(printf '%s\n' "$log" | grep -c '^  ok')
    if [ "$t" = jpeg ] && [ $rc -eq 0 ]; then    # the pictures it wrote are looked into: the JPEGs, decoded
        if ! checked=$("${PYTHON:-python3}" tools/jpeg_check.py "$OUT" 2>&1); then
            echo "FAIL  $t"; printf '%s\n' "$checked"; fails=$((fails + 1))
            continue
        fi
    fi
    case $rc in
    0) echo "ok    $t ($oks checks)" ;;
    1) echo "FAIL  $t"; printf '%s\n' "$log" | grep FAIL; fails=$((fails + 1)) ;;
    *) echo "ERROR $t (exit $rc)"; printf '%s\n' "$log" | tail -3; fails=$((fails + 1)) ;;
    esac
done
[ $fails -eq 0 ] && echo "all passed" || { echo "$fails failed"; exit 1; }
