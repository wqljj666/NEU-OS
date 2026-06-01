#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs directory_mutation_permissions "$(cat <<'EOF'
Y
root
root
mkdir drop
chmod 703 drop
login usr1
usr1
cd drop
create mine owned
cd /
login root
root
chmod 701 drop
login usr1
usr1
rename drop/mine drop/newmine
delete drop/mine
link drop/mine drop/linked
copy drop/mine drop
move drop/mine drop
login root
root
chmod 703 drop
cd drop
dir
logout
EOF
)")"

assert_count_at_least "$log_file" "无权限" 5 "directory write permission gates rename/delete/link/copy/move"
assert_contains "$log_file" "[type]FILE [name]mine [owner]usr1" "original file remains after denied directory mutations"
assert_not_contains "$log_file" "[name]newmine" "rename without parent directory write permission is blocked"
assert_not_contains "$log_file" "[name]linked" "link without destination directory write permission is blocked"
assert_not_contains "$log_file" "删除文件drop/mine" "delete without parent directory write permission is blocked"
assert_not_contains "$log_file" "错误指令" "directory mutation permission scenario uses recognized commands"
assert_not_contains "$log_file" "Segmentation fault" "directory mutation permission flow does not crash"
