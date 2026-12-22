#!/bin/bash
# Host test of the MWC part of ysce_public patch 13 (ysthreadpool.cpp):
# which threads ask for a worker core, their names, the log line, and that
# nothing changes without MWC. Fakes UnixLib's pthread_mwc_default_np and
# sysconf(_SC_NPROCESSORS_ONLN), and watches pthread_create.
#   WORK=<patched clones> tests/host-mwc/run.sh
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
: "${WORK:?set WORK (the build work directory)}"
S="$WORK/ysce_public/src/ysclass11/src"
OUT=${OUT:-$(mktemp -d)}
g++ -std=c++11 -g -O1 -D__riscos__ -include "$HERE/fake/mwc.h" -I"$S" -o "$OUT/test_mwc" \
  "$HERE/test_mwc.cpp" "$S/ysthreadpool.cpp" -lpthread -ldl
fails=0
for mode in mwc nomwc off threadsoff nest; do
  "$OUT/test_mwc" $mode || fails=$((fails+1))
done
[ $fails -eq 0 ] && echo "host-mwc: all modes passed" || { echo "host-mwc: $fails mode(s) failed"; exit 1; }
