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

non_root_log="$(run_fs format_non_root "$(cat <<'EOF'
Y
root
root
mkdir keep
login usr1
usr1
format
dir
logout
EOF
)")"

assert_contains "$non_root_log" "无权限" "non-root users cannot format the filesystem"
assert_contains "$non_root_log" "usr1:/" "non-root format denial keeps the current user"
assert_contains "$non_root_log" "[name]keep" "non-root format denial preserves existing directories"
assert_not_contains "$non_root_log" "文件系统已格式化，当前用户已切换为root。" "non-root format does not run VolumeManager::format"
assert_not_contains "$non_root_log" "Segmentation fault" "non-root format denial does not crash"
