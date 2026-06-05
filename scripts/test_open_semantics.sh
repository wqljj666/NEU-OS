#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs open_semantics "$(cat <<'EOF'
Y
root
root
create a
write a 0 fail
read a
open a
write a 0 ok
read a
close a
read a
logout
EOF
)")"

assert_contains "$log_file" "未打开文件" "write is rejected before open"
assert_count_at_least "$log_file" "未打开" 2 "read is rejected before open and after close"
assert_contains "$log_file" "ok" "read succeeds while the file is open"
assert_not_contains "$log_file" "文件已打开" "create no longer leaves the file open"
assert_not_contains "$log_file" "Segmentation fault" "open semantics flow does not crash"
