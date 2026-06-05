#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

input=$'Y\nroot\nroot\ndf\n'
for i in $(seq 1 114); do
  input+="create f$i"$'\n'
done
input+=$'df\ndelfile f114\ndf\nlogout\n'

log_file="$(run_fs directory_truncate "$input")"
mapfile -t free_counts < <(
  grep '\[blocks\]total' "$log_file" | grep -oE '\[free\][0-9]+' | sed 's/\[free\]//'
)

if (( ${#free_counts[@]} != 3 )); then
  echo "FAIL directory truncate exposes three df block counts"
  echo "Log: $log_file"
  exit 1
fi

initial_free="${free_counts[0]}"
after_create_free="${free_counts[1]}"
after_delete_free="${free_counts[2]}"

if (( after_create_free < initial_free )); then
  echo "PASS growing a directory beyond one block consumes storage"
else
  echo "FAIL growing a directory beyond one block consumes storage"
  echo "initial=$initial_free after_create=$after_create_free"
  echo "Log: $log_file"
  exit 1
fi

if (( after_delete_free == after_create_free + 1 )); then
  echo "PASS removing the last cross-block directory entry releases its tail block"
else
  echo "FAIL removing the last cross-block directory entry releases its tail block"
  echo "after_create=$after_create_free after_delete=$after_delete_free"
  echo "Log: $log_file"
  exit 1
fi

assert_not_contains "$log_file" "Segmentation fault" "directory tail truncation flow does not crash"
