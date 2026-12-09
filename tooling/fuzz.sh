#!/usr/bin/env bash
# Fuzz us_parse_product_line with libFuzzer (stage 3.2.6).
#
# Usage:
#   tooling/fuzz.sh [runs]
#
# Default is 1 000 000 runs. The first corpus directory is writable; the
# committed seed corpus in fuzz/corpus is regenerated before every run.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
runs="${1:-1000000}"
out="$root/artifacts/fuzz"
corpus="$out/corpus"
crashes="$out/crashes"

mkdir -p "$out" "$corpus" "$crashes"

echo "== build =="
"$root/tooling/build.sh" fuzz 2>&1 | tee "$out/build-fuzz.log"

echo "== corpus =="
python3 "$root/fuzz/generate_corpus.py" "$root/fuzz/corpus" | tee "$out/corpus.log"
rm -rf "$corpus"
mkdir -p "$corpus"
cp "$root"/fuzz/corpus/seed-*.bin "$corpus"/

echo "== fuzz ($runs runs) =="
set +e
"$root/build/fuzz/fuzz_import" "$corpus" \
    -runs="$runs" \
    -max_len=128 \
    -timeout=10 \
    -rss_limit_mb=2048 \
    -artifact_prefix="$crashes/" \
    -print_final_stats=1 2>&1 | tee "$out/fuzz.log"
status=${PIPESTATUS[0]}
set -e

crash_count="$(find "$crashes" -type f | wc -l)"
{
    echo "fuzz exit=$status"
    echo "crashes=$crash_count"
} | tee -a "$out/fuzz.log"

grep -E "Done|stat::|ERROR|SUMMARY|crash" "$out/fuzz.log" | tail -n 30 || true
exit "$status"