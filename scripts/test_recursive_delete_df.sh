#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs recursive_delete_df "$(cat <<'EOF'
Y
root
root
df
mkdir tree
mkdir tree/sub
create tree/sub/a alpha
create tree/sub/b beta
df
deldir tree
df
dir
cd tree
logout
EOF
)")"

mapfile -t free_counts < <(grep -oE '\[free\][0-9]+' "$log_file" | sed 's/\[free\]//')

if (( ${#free_counts[@]} < 3 )); then
  echo "FAIL recursive delete exposes df free counts"
  echo "Log: $log_file"
  exit 1
fi

initial_free="${free_counts[0]}"
after_create_free="${free_counts[2]}"
after_delete_free="${free_counts[4]}"

if (( after_create_free < initial_free )); then
  echo "PASS creating nested directories/files consumes blocks"
else
  echo "FAIL creating nested directories/files consumes blocks"
  echo "initial=$initial_free after_create=$after_create_free"
  echo "Log: $log_file"
  exit 1
fi

if (( after_delete_free == initial_free )); then
  echo "PASS recursive deldir releases nested file and directory blocks"
else
  echo "FAIL recursive deldir releases nested file and directory blocks"
  echo "initial=$initial_free after_delete=$after_delete_free"
  echo "Log: $log_file"
  exit 1
fi

assert_contains "$log_file" "无此目录" "deleted recursive directory cannot be entered"
assert_not_contains "$log_file" "[name]tree" "deleted recursive directory is absent from root listing"
assert_not_contains "$log_file" "Segmentation fault" "recursive delete flow does not crash"
