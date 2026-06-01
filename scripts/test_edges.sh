#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs edges "$(cat <<'EOF'
Y
root
root
write missing 0 hello
mkdir test
mkdir test
cd missing_dir
write test 0 hello
cd test
close never_opened
create a
create a
write a 0 closed
open a
write a -1 bad
write a abc bad
logout
EOF
)")"

assert_contains "$log_file" "当前目录没有此文件" "writing a missing file is rejected"
assert_contains "$log_file" "目录下已存在相同名字" "duplicate directory creation is rejected"
assert_contains "$log_file" "无此目录" "cd into a missing directory is rejected"
assert_contains "$log_file" "文件未打开或不是文件类型" "writing a directory is rejected"
assert_contains "$log_file" "不存在的文件" "closing a missing file is reported"
assert_contains "$log_file" "当前目录已经有a" "duplicate file creation is rejected"
assert_contains "$log_file" "未打开文件" "create does not implicitly open files"
assert_count_at_least "$log_file" "Position must be non-negative" 2 "negative and non-numeric write offsets are rejected"
assert_not_contains "$log_file" "Segmentation fault" "edge cases do not crash"
