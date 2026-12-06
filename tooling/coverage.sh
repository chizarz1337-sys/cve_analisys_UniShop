#!/usr/bin/env bash
# Build with gcov instrumentation, run the tests and produce gcovr reports
# for src/ (text, branch text, JSON summary and HTML).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="$root/artifacts/coverage"
mkdir -p "$out"

"$root/tooling/build.sh" coverage 2>&1 | tee "$out/build-coverage.log"
ctest --test-dir "$root/build/coverage" --output-on-failure 2>&1 | tee "$out/ctest-coverage.log"

gcovr --root "$root" --filter 'src/' \
    --gcov-ignore-parse-errors suspicious_hits.warn \
    --txt "$out/coverage.txt" \
    --json-summary-pretty --json-summary "$out/coverage-summary.json" \
    --html-details "$out/index.html"

gcovr --root "$root" --filter 'src/' \
    --gcov-ignore-parse-errors suspicious_hits.warn \
    --txt-metric branch --txt "$out/coverage-branches.txt"

cat "$out/coverage.txt"
echo
cat "$out/coverage-branches.txt"