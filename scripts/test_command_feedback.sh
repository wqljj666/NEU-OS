#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs command_feedback "$(cat <<'EOF'
Y
root
root
mkdir /archive
mkdir /proj
create /proj/readme hello
open /proj/readme rw
write /proj/readme 0 hi
append /proj/readme there
copy /proj/readme /archive
rename /archive/readme /archive/readme_copy
move /archive/readme_copy /proj
link /proj/readme_copy /proj/readme_link
chmod 640 /proj/readme_link
groupadd dev
useradd guest guest
passwd guest guest2
usermod guest dev
chgrp dev /proj/readme_link
load /tmp/not-exist /proj/readme_link
userdel nobody
logout
EOF
)"
)"

assert_contains "$log_file" "目录创建成功" "mkdir reports success"
assert_contains "$log_file" "文件创建成功" "create reports success"
assert_contains "$log_file" "打开成功" "open reports success"
assert_contains "$log_file" "写入成功" "write reports success"
assert_contains "$log_file" "追加成功" "append reports success"
assert_contains "$log_file" "复制成功" "copy reports success"
assert_contains "$log_file" "重命名成功" "rename reports success"
assert_contains "$log_file" "移动成功" "move reports success"
assert_contains "$log_file" "链接成功" "link reports success"
assert_contains "$log_file" "权限修改成功" "chmod reports success"
assert_contains "$log_file" "用户组创建成功" "groupadd reports success"
assert_contains "$log_file" "用户创建成功" "useradd reports success"
assert_contains "$log_file" "密码修改成功" "passwd reports success"
assert_contains "$log_file" "用户加入组成功" "usermod reports success"
assert_contains "$log_file" "所属组修改成功" "chgrp reports success"
assert_contains "$log_file" "不存在文件/tmp/not-exist" "failed load still reports the original error"
assert_contains "$log_file" "该用户不存在" "failed userdel still reports the original error"
assert_not_contains "$log_file" "导入成功" "failed load does not report success"
assert_not_contains "$log_file" "用户删除成功" "failed userdel does not report success"
assert_not_contains "$log_file" "错误指令" "feedback scenario uses recognized commands"
assert_not_contains "$log_file" "Segmentation fault" "feedback flow does not crash"
