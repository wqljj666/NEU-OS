#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs paths "$(cat <<'EOF'
Y
root
root
mkdir /alpha
mkdir /alpha/beta
create /alpha/beta/note
open /alpha/beta/note
write /alpha/beta/note 0 pathok
read /alpha/beta/note
cd /alpha/beta
cd .
create ./dotnote dot
open ./dotnote
read ./dotnote
create ../sibling
open ../sibling
write ../sibling 0 sibling
read /alpha/sibling
rename /alpha/sibling /alpha/renamed
read /alpha/renamed
mkdir /dst
copy /alpha/beta/note /dst
move /alpha/renamed /dst
cd /dst
dir
open note
read note
read renamed
delete /dst/renamed
dir
logout
EOF
)")"

assert_contains "$log_file" "pathok" "absolute path read/write works"
assert_contains "$log_file" "sibling" "relative parent path read/write works"
assert_contains "$log_file" "dot" "relative current-directory path works"
assert_contains "$log_file" "[type]FILE [name]note [owner]root" "copy with absolute source and destination paths works"
assert_contains "$log_file" "[type]FILE [name]renamed [owner]root" "move and rename with paths work"
assert_contains "$log_file" "删除文件/dst/renamed" "delete alias removes a file by path"
assert_not_contains "$log_file" "无此目录" "multi-level cd/path resolution succeeds"
assert_not_contains "$log_file" "当前目录没有此文件" "multi-level file path resolution succeeds"
assert_not_contains "$log_file" "错误指令" "delete alias is recognized"
assert_not_contains "$log_file" "Segmentation fault" "path flow does not crash"
