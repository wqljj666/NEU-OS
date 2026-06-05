#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs permissions "$(cat <<'EOF'
Y
root
root
create secret hidden
login usr1
usr1
open secret r
read secret
login root
root
chmod 604 secret
login usr1
usr1
open secret r
read secret
close secret
login root
root
chmod 600 secret
login usr1
usr1
open secret r
read secret
logout
EOF
)")"

assert_contains "$log_file" "hidden" "chmod can grant read permission to other users"
assert_count_at_least "$log_file" "无权限" 2 "default and restored restrictive modes deny other users"
assert_not_contains "$log_file" "权限模式错误" "valid chmod mode is accepted"
assert_not_contains "$log_file" "错误指令" "chmod command is recognized"
assert_not_contains "$log_file" "Segmentation fault" "permission flow does not crash"
