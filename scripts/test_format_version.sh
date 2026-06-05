#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

truncate -s $((50 * 1024 * 1024 + 4096)) "$TEST_WORK_DIR/MyFileSystem"

log_file="$(run_fs format_version "$(cat <<'EOF'
N
root
root
users
logout
EOF
)")"

assert_contains "$log_file" "文件系统格式不兼容，将重新格式化。" "mount rejects an incompatible same-size disk image clearly"
assert_contains "$log_file" "登陆成功！欢迎您，root" "automatic reformat restores the default root account"
assert_contains "$log_file" "[name]usr8 [parent]root" "automatic reformat initializes the full default user table"
assert_not_contains "$log_file" "Segmentation fault" "format-version recovery flow does not crash"
