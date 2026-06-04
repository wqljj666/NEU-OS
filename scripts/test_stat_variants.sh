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
stat note
stat alias
logout
EOF
)")"

assert_contains "$log_file" "[type]DIRE [name]docs" "stat reports directory inode metadata"
assert_contains "$log_file" "[owner]root [group]root [mode]755" "stat reports default directory mode"
assert_contains "$log_file" "[single]N/A" "stat marks directories as not using file indirect indexes"
assert_contains "$log_file" "[double]N/A" "stat marks directories as not using double-indirect indexes"
assert_contains "$log_file" "[triple]N/A" "stat marks directories as not using triple-indirect indexes"
assert_contains "$log_file" "[type]FILE [name]alias" "stat reports a hard link as another regular-file name"
assert_count_at_least "$log_file" "[size]5 [link]2" 2 "stat reports the shared link count through both names"
note_inode="$(grep -F '[type]FILE [name]note [inode]' "$log_file" | sed -E 's/.*\[inode\]([0-9]+).*/\1/' | head -n 1)"
alias_inode="$(grep -F '[type]FILE [name]alias [inode]' "$log_file" | sed -E 's/.*\[inode\]([0-9]+).*/\1/' | head -n 1)"
if [[ -n "$note_inode" && "$note_inode" == "$alias_inode" ]]; then
  echo "PASS hard-link names resolve to the same inode"
else
  echo "FAIL hard-link names should resolve to the same inode"
  exit 1
fi
assert_not_contains "$log_file" "[target_inode]" "hard links no longer use wrapper inodes"
assert_not_contains "$log_file" "不存在该文件" "stat targets exist"
assert_not_contains "$log_file" "错误指令" "stat command is recognized"
assert_not_contains "$log_file" "Segmentation fault" "stat variants flow does not crash"
