#!/usr/bin/env bash
# Report availability and versions of the tools used in the study.
# Required tools cause a non-zero exit when missing; optional tools do not.
set -u

required=(cmake ninja gcc clang cppcheck scan-build clang-tidy valgrind gcovr git)
optional=(mull-runner mull clang-format gdb strace)

missing=0

echo "== required =="
for tool in "${required[@]}"; do
    if path="$(command -v "$tool")"; then
        printf '%-14s %s\n' "$tool" "$path"
    else
        printf '%-14s MISSING\n' "$tool"
        missing=1
    fi
done

echo
echo "== optional =="
for tool in "${optional[@]}"; do
    if path="$(command -v "$tool")"; then
        printf '%-14s %s\n' "$tool" "$path"
    else
        printf '%-14s MISSING\n' "$tool"
    fi
done

exit "$missing"