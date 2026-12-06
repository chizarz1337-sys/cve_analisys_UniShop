#!/usr/bin/env bash
# Run the CTest suite for a previously built configuration.
#
# Usage:
#   tooling/run_tests.sh [plain|asan|coverage]
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
config="${1:-plain}"
build_dir="${BUILD_DIR:-$root/build/$config}"

if [[ ! -d "$build_dir" ]]; then
    echo "build directory not found: $build_dir" >&2
    echo "run tooling/build.sh $config first" >&2
    exit 2
fi

case "$config" in
    asan)
        export ASAN_OPTIONS="detect_leaks=1:abort_on_error=0:print_stacktrace=1"
        export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=0"
        ;;
esac

ctest --test-dir "$build_dir" --output-on-failure