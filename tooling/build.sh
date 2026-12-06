#!/usr/bin/env bash
# Configure and build one of the supported UniShop configurations.
#
# Usage:
#   tooling/build.sh [plain|asan|coverage|fuzz]
#
# Environment:
#   BUILD_DIR   override the build directory (default: build/<config>)
#   CC          C compiler (default: system default, fuzz defaults to clang)
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
config="${1:-plain}"
build_dir="${BUILD_DIR:-$root/build/$config}"

case "$config" in
    plain)
        options=(-DCMAKE_BUILD_TYPE=Debug)
        ;;
    asan)
        options=(-DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON)
        ;;
    coverage)
        options=(-DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON)
        ;;
    fuzz)
        options=(-DCMAKE_BUILD_TYPE=Debug -DBUILD_FUZZERS=ON)
        export CC="${CC:-clang}"
        ;;
    *)
        echo "usage: $0 [plain|asan|coverage|fuzz]" >&2
        exit 2
        ;;
esac

cmake -S "$root" -B "$build_dir" -G Ninja "${options[@]}"
cmake --build "$build_dir"