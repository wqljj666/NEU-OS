#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs delete_large_file_releases_index "$(cat <<'EOF'
Y
root
root
df
create big
open big rw
write big 45056 x
close big
delfile big
df
logout
EOF
)")"

mapfile -t free_counts < <(grep '\[blocks\]' "$log_file" | grep -oE '\[free\][0-9]+' | sed 's/\[free\]//')

if (( ${#free_counts[@]} != 2 )); then
  echo "FAIL expected two block usage reports"
  echo "Log: $log_file"
  exit 1
fi

if (( free_counts[0] != free_counts[1] )); then
  echo "FAIL deleting an indexed file must release its second-level index block"
  echo "before=${free_counts[0]} after=${free_counts[1]}"
  echo "Log: $log_file"
  exit 1
fi

echo "PASS deleting an indexed file releases every allocated block"
