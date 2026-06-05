#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

import_file="$LOG_DIR/inode_reuse_import.txt"
printf 'reused inode remains writable' >"$import_file"

log_file="$(run_fs open_inode_reuse "$(cat <<EOF
Y
root
root
create source data
link source alias
open alias r
unlink source
unlink alias
create imported
open imported rw
load $import_file imported
stat imported
logout
EOF
)")"

assert_contains "$log_file" "[size]29 [link]1" "reused inode receives imported content"
assert_not_contains "$log_file" "文件已打开" "unlink clears the removed link inode from the open table"
assert_not_contains "$log_file" "导入文件失败" "reused inode does not inherit a stale open mode"
