#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs access_control "$(cat <<'EOF'
Y
root
root
groupadd dev
usermod usr1 dev
create protected rootdata
login usr1
usr1
chmod 777 protected
chgrp dev protected
login root
root
stat protected
mkdir drop
chmod 703 drop
login usr1
usr1
create drop/mine owned
chmod 604 drop/mine
chgrp dev drop/mine
stat drop/mine
open drop/mine r
read drop/mine
logout
EOF
)")"

assert_count_at_least "$log_file" "无权限" 2 "non-owner cannot chmod or chgrp another user's file"
assert_contains "$log_file" "[owner]root [group]root [mode]600" "denied metadata changes leave the root-owned file unchanged"
assert_contains "$log_file" "[owner]usr1 [group]dev [mode]604" "owner can chmod and assign a group they belong to"
assert_contains "$log_file" "owned" "owner can still read the file after metadata changes"
assert_not_contains "$log_file" "错误指令" "access-control commands are recognized"
assert_not_contains "$log_file" "Segmentation fault" "access-control flow does not crash"
