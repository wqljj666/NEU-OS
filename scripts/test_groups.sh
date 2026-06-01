#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs groups "$(cat <<'EOF'
Y
root
root
groupadd dev
usermod usr1 dev
create team groupdata
chgrp dev team
chmod 640 team
groups
login usr1
usr1
open team r
read team
logout
EOF
)")"

assert_contains "$log_file" "[group]dev" "groupadd creates a group"
assert_contains "$log_file" "[group]dev [user]usr1" "usermod adds a user to a group"
assert_contains "$log_file" "groupdata" "group member can read a group-readable file"
assert_not_contains "$log_file" "文件未以读模式打开" "group access reaches the file read path"
assert_not_contains "$log_file" "错误指令" "group commands are recognized"
assert_not_contains "$log_file" "Segmentation fault" "group flow does not crash"
