#!/usr/bin/env bash
# Run the plain test binary under Valgrind memcheck.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="$root/artifacts/valgrind"
mkdir -p "$out"

"$root/tooling/build.sh" plain >/dev/null

set +e
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
    --error-exitcode=99 \
    "$root/build/plain/unishop_tests" > "$out/valgrind.log" 2>&1
status=$?
set -e
cat "$out/valgrind.log"
echo "exit=$status" | tee -a "$out/valgrind.log"
exit "$status"