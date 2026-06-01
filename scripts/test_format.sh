#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs format "$(cat <<'EOF'
Y
root
root
mkdir before
format
dir
users
logout
EOF
)")"

assert_contains "$log_file" "文件系统已格式化，当前用户已切换为root。" "format command completes and resets current user"
assert_contains "$log_file" "[name]root [parent]root" "root user exists after format command"
assert_not_contains "$log_file" "[name]before" "old directory is removed by format command"
assert_not_contains "$log_file" "当前路径不存在" "current directory is reset after format command"
assert_not_contains "$log_file" "Segmentation fault" "format command does not crash"
