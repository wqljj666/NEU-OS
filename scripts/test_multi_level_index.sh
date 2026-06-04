#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs multi_level_index "$(cat <<'EOF'
Y
root
root
create big
open big rw
write big 4222976 D
stat big
logout
EOF
)"
)"

assert_contains "$log_file" "[size]4222977 [link]1" "sparse write reaches the double-indirect range"
assert_contains "$log_file" "[direct]0" "sparse double-indirect write does not allocate direct blocks"
assert_contains "$log_file" "[single]0" "sparse double-indirect write does not allocate single-indirect blocks"
assert_matches "$log_file" "\\[double\\][1-9][0-9]*" "double-indirect root is allocated"
assert_matches "$log_file" "\\[double_index\\][1-9][0-9]*" "double-indirect child index block is allocated"
assert_matches "$log_file" "\\[double_data\\][1-9][0-9]*" "double-indirect data block is allocated"
assert_contains "$log_file" "[triple]0" "triple-indirect slot remains unused on this volume"
assert_not_contains "$log_file" "错误指令" "multi-level index commands are recognized"
assert_not_contains "$log_file" "Segmentation fault" "multi-level index flow does not crash"
