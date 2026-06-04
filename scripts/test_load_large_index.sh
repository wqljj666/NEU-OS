#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

import_file="$LOG_DIR/large_import.txt"
perl -e 'print "A" x 49152' >"$import_file"

log_file="$(run_fs load_large_index "$(cat <<EOF
Y
root
root
create big
open big rw
load $import_file big
stat big
df
logout
EOF
)")"

assert_contains "$log_file" "[size]49152 [link]1" "load imports a file larger than the direct index area"
assert_matches "$log_file" "\\[single\\][1-9][0-9]*" "large loaded file allocates a single-indirect index block"
assert_matches "$log_file" "\\[single_data\\][1-9][0-9]*" "single-indirect index points to data blocks"
assert_contains "$log_file" "[max_file_size]50765824" "df reports maximum indexed file size after large load"
assert_not_contains "$log_file" "不存在文件" "load source and destination are found"
assert_not_contains "$log_file" "错误指令" "load/stat/df commands are recognized"
assert_not_contains "$log_file" "Segmentation fault" "large load flow does not crash"
