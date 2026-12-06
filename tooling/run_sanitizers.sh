#!/usr/bin/env bash
# Build with ASan+UBSan and run the test binary directly so sanitizer
# diagnostics are not hidden by CTest.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="$root/artifacts/sanitizers"
mkdir -p "$out"

"$root/tooling/build.sh" asan 2>&1 | tee "$out/build-asan.log"

export ASAN_OPTIONS="detect_leaks=1:abort_on_error=0:print_stacktrace=1"
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=0"

set +e
"$root/build/asan/unishop_tests" > "$out/tests-asan.log" 2>&1
status=$?
set -e
cat "$out/tests-asan.log"
echo "exit=$status" | tee -a "$out/tests-asan.log"
exit "$status"