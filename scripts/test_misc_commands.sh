#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs misc_commands "$(cat <<'EOF'
Y
root
root
help
log
log
mkdir tmp
chmod 777 tmp
useradd temp pass
users
login temp
pass
cd tmp
create own data
open own
append own plus
read own
close own
cd /
login root
root
userdel temp
login temp
pass
create doomed bye
open doomed
read doomed
close doomed
delfile doomed
dir
clear
logout
EOF
)")"

assert_contains "$log_file" "---help---------------------------显示当前页面" "help prints the command list"
assert_contains "$log_file" "日志已开启" "log command can enable logging"
assert_contains "$log_file" "日志已关闭" "log command can disable logging"
assert_contains "$log_file" "[name]temp [parent]root" "useradd creates a new user"
assert_contains "$log_file" "temp:/" "newly added user can log in"
assert_contains "$log_file" "dataplus" "append extends an opened file"
assert_contains "$log_file" "用户不存在" "userdel removes the user account"
assert_contains "$log_file" "删除文件doomed" "delfile removes a file by the original command name"
assert_not_contains "$log_file" "[name]doomed " "delfile target is absent from directory listing"
assert_not_contains "$log_file" "错误指令" "misc commands are recognized"
assert_not_contains "$log_file" "Segmentation fault" "misc command flow does not crash"
