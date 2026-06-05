#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs unlink "$(cat <<'EOF'
Y
root
root
create a linked
link a la
unlink a
open la
read la
unlink la
dir
logout
EOF
)")"

assert_contains "$log_file" "linked" "hard link remains readable after unlinking the original name"
assert_contains "$log_file" "删除链接a" "unlink removes one directory name when link count remains"
assert_contains "$log_file" "删除文件la" "unlink removes final link and file data"
assert_not_contains "$log_file" "[name]a " "original name is absent after unlink"
assert_not_contains "$log_file" "[name]la " "link name is absent after final unlink"
assert_not_contains "$log_file" "错误指令" "unlink command is recognized"
assert_not_contains "$log_file" "Segmentation fault" "unlink flow does not crash"
