#!/bin/bash
# host-side checks of round A2c part 1: flterm make check, flgm data tests, the fluserdir.h helper
cd "$(dirname "$0")/../.." || exit 1
rc=0
make -C src/flterm check 2>&1 | tail -3 || rc=1
make -C src/flterm check >/dev/null 2>&1 || { echo "FAIL flterm make check"; rc=1; }
sh src/flgm/tests/check.sh 2>&1 | grep -E "uptime|passed|failed" || rc=1
cc -std=c17 -D_GNU_SOURCE -Wall -Wextra -I src/flui -o /tmp/userdir-test build/m29/userdir-test.c || rc=1
/tmp/userdir-test || rc=1
exit $rc
