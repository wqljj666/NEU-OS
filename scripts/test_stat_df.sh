#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs stat_df "$(cat <<'EOF'
Y
root
root
df
create big seed
open big rw
write big 45056 tail
stat big
free
logout
EOF
)")"

assert_count_at_least "$log_file" "[blocks]total" 2 "df and free both show block usage"
assert_count_at_least "$log_file" "[inodes]total" 2 "df and free both show inode usage"
assert_contains "$log_file" "[max_file_size]50765824" "df reports the indexed maximum file size"
assert_contains "$log_file" "[type]FILE [name]big" "stat reports the file type and name"
assert_contains "$log_file" "[owner]root [group]root [mode]600" "stat reports owner, group, and mode"
assert_contains "$log_file" "[size]45060 [link]1" "stat reports sparse write file size and link count"
assert_contains "$log_file" "[direct]4" "stat reports direct block indexes"
assert_contains "$log_file" "[single]5" "stat reports the single-indirect index block"
assert_contains "$log_file" "[single_data]6" "stat reports data blocks behind the single-indirect index"
assert_contains "$log_file" "[double]0" "stat reports the double-indirect index slot"
assert_contains "$log_file" "[triple]0" "stat reports the triple-indirect index slot"
assert_not_contains "$log_file" "错误指令" "stat/df/free commands are recognized"
assert_not_contains "$log_file" "Segmentation fault" "stat/df/free flow does not crash"
