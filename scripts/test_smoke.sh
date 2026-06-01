#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs smoke "$(cat <<'EOF'
Y
root
root
users
mkdir test
cd test
create a
open a
write a 0 hello
read a
close a
cd ..
dir
logout
EOF
)")"

assert_contains "$log_file" "登陆成功！欢迎您，root" "root can log in after formatting"
assert_contains "$log_file" "[name]root [parent]root" "default root user exists"
assert_contains "$log_file" "hello" "written file content can be read back"
assert_contains "$log_file" "[type]DIRE [name]test [owner]root" "created directory appears in root listing"
assert_not_contains "$log_file" "错误指令" "no invalid command was reported"
