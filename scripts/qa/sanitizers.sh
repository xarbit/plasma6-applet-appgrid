#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Every test under AddressSanitizer and UndefinedBehaviorSanitizer: a build
# of its own (the ci preset, Debug, instrumented), then ctest. A use after
# free, an overflow or undefined behaviour stops the test with a report in
# <build dir>.ctest.log. Leaks are not reported (Qt's own at exit are many).
# Takes long: run it in the background.
#
# Usage: scripts/qa/sanitizers.sh [build dir]
set -u
cd "$(dirname "$0")/../.."
B=$(realpath -m "${1:-build-asan}")
cmake --preset ci -B "$B" -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined" -DCMAKE_SHARED_LINKER_FLAGS="-fsanitize=address,undefined" > "$B.configure.log" 2>&1 || { echo CONFIGURE FAILED; exit 1; }
cmake --build "$B" -j10 > "$B.build.log" 2>&1 || { echo BUILD FAILED; tail -20 "$B.build.log"; exit 1; }
export ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:halt_on_error=1:print_stacktrace=1
export UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
export DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus LC_ALL=C QT_QPA_PLATFORM=offscreen
status=0
ctest --test-dir "$B" --output-on-failure -j4 --timeout 900 > "$B.ctest.log" 2>&1 || status=$?
tail -15 "$B.ctest.log"
# ctest's verdict, not tail's (review 2026-12-27, R4-MIS).
exit "$status"
