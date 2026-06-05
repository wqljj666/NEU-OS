#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs delete_current_directory "$(cat <<'EOF'
Y
root
root
mkdir a
cd a
deldir /a
cd /
dir
logout
EOF
)")"

assert_not_contains "$log_file" "当前路径不存在" "deleting the current directory is rejected"
assert_contains "$log_file" "[type]DIRE [name]a" "the rejected deletion leaves the current directory reachable"
