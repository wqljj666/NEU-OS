#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs tree "$(cat <<'EOF'
Y
root
root
mkdir /proj
mkdir /proj/src
create /proj/src/readme hello
mkdir /proj/docs
create /proj/docs/spec text
tree /
tree /proj
chmod 701 /proj/docs
useradd guest guest
login guest
guest
tree /proj
logout
EOF
)"
)"

assert_contains "$log_file" "---tree [dir_name]----------------递归显示目录树" "help lists the tree command"
assert_contains "$log_file" "/" "tree can print the root"
assert_contains "$log_file" "\`-- proj/" "tree shows a directory under root"
assert_contains "$log_file" "    |-- src/" "tree shows nested directories under root"
assert_contains "$log_file" "|   \`-- readme" "tree shows nested files"
assert_contains "$log_file" "proj/" "tree can start from a specified directory"
assert_contains "$log_file" "\`-- [permission denied]" "tree reports directories that cannot be expanded"
assert_not_contains "$log_file" "错误指令" "tree command is recognized"
assert_not_contains "$log_file" "Segmentation fault" "tree flow does not crash"
