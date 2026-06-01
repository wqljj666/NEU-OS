#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs stat_variants "$(cat <<'EOF'
Y
root
root
mkdir docs
create note hello
link note alias
stat docs
stat alias
logout
EOF
)")"

assert_contains "$log_file" "[type]DIRE [name]docs" "stat reports directory inode metadata"
assert_contains "$log_file" "[owner]root [group]root [mode]755" "stat reports default directory mode"
assert_contains "$log_file" "[second]N/A" "stat marks directories as not using file second-level index"
assert_contains "$log_file" "[type]LINK [name]alias" "stat reports link inode metadata"
assert_contains "$log_file" "[target_name]note [target_type]FILE" "stat reports hard-link target metadata"
assert_contains "$log_file" "[size]5 [link]2" "stat reports shared link count and target size"
assert_not_contains "$log_file" "不存在该文件" "stat targets exist"
assert_not_contains "$log_file" "错误指令" "stat command is recognized"
assert_not_contains "$log_file" "Segmentation fault" "stat variants flow does not crash"
