#!/usr/bin/env bash
# Static analysis (stage 3.2.5): cppcheck, Clang Static Analyzer and clang-tidy.
#
# Usage:
#   tooling/static.sh [current|baseline]
#
# Artifacts are written to artifacts/static/.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
target="${1:-current}"
out="$root/artifacts/static"
mkdir -p "$out"

case "$target" in
    current)
        src_root="$root"
        build_dir="/tmp/opencode/build-static-current"
        tidy_dir="/tmp/opencode/build-tidy-current"
        report_dir="$out/scan-build-current"
        ;;
    baseline)
        worktree="/tmp/opencode/unishop-baseline"
        if [[ ! -d "$worktree" ]]; then
            mkdir -p "$(dirname "$worktree")"
            git -C "$root" worktree add --detach "$worktree" baseline-buggy >/dev/null
        fi
        src_root="$worktree"
        build_dir="/tmp/opencode/build-static-baseline"
        tidy_dir="/tmp/opencode/build-tidy-baseline"
        report_dir="$out/scan-build-baseline"
        ;;
    *)
        echo "usage: $0 [current|baseline]" >&2
        exit 2
        ;;
esac

echo "== cppcheck ($target) =="
set +e
(
    cd "$src_root"
    cppcheck --enable=warning,style,performance,portability --inconclusive \
        --error-exitcode=1 -Iinclude src 2> "$out/cppcheck-$target.log"
)
status=$?
set -e
echo "exit=$status" >> "$out/cppcheck-$target.log"
echo "cppcheck exit=$status"

echo "== scan-build ($target) =="
rm -rf "$build_dir" "$report_dir"
scan-build -o "$report_dir" cmake -S "$src_root" -B "$build_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=OFF \
    > "$out/scan-build-$target-configure.log" 2>&1
set +e
scan-build --status-bugs -o "$report_dir" cmake --build "$build_dir" \
    > "$out/scan-build-$target-build.log" 2>&1
status=$?
set -e
echo "scan-build exit=$status"
grep -E "bugs found|No bugs" "$out/scan-build-$target-build.log" || true

if command -v clang-tidy >/dev/null 2>&1; then
    echo "== clang-tidy ($target) =="
    cmake -S "$src_root" -B "$tidy_dir" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_C_COMPILER=clang -DBUILD_TESTING=OFF \
        > "$out/clang-tidy-$target-configure.log" 2>&1
    set +e
    clang-tidy -p "$tidy_dir" --checks='-*,clang-analyzer-*,bugprone-*,cert-*' \
        "$src_root"/src/*.c > "$out/clang-tidy-$target.log" 2>&1
    status=$?
    set -e
    echo "clang-tidy warnings=$(grep -c 'warning:' "$out/clang-tidy-$target.log" || true)"
    echo "clang-tidy exit=$status"
fi