#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs create_with_content "$(cat <<'EOF'
Y
root
root
create seeded hello world
open seeded
read seeded
logout
EOF
)")"

assert_contains "$log_file" "hello world" "create can write initial content on the same command line"
assert_not_contains "$log_file" "未打开文件" "create-with-content uses a temporary internal open"
assert_not_contains "$log_file" "错误指令" "create-with-content does not corrupt command parsing"
assert_not_contains "$log_file" "Segmentation fault" "create-with-content flow does not crash"
