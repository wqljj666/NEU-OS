#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

first_log="$(run_fs persistence_create "$(cat <<'EOF'
Y
root
root
mkdir persist
cd persist
create note
open note
write note 0 saved
logout
EOF
)")"

second_log="$(run_fs persistence_reopen "$(cat <<'EOF'
N
root
root
cd persist
open note
read note
logout
EOF
)")"

assert_contains "$first_log" "登陆成功！欢迎您，root" "initial run can create persisted data"
assert_contains "$second_log" "登陆成功！欢迎您，root" "filesystem can reopen without formatting"
assert_contains "$second_log" "saved" "file content survives CloseFileSystem/OpenFileSystem"
assert_not_contains "$second_log" "无此目录" "persisted directory is still reachable"
assert_not_contains "$second_log" "当前目录没有此文件" "persisted file is still reachable"
