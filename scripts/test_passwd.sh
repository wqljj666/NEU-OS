#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs passwd "$(cat <<'EOF'
Y
root
root
passwd root newroot
login root
root
login root
newroot
useradd alice oldpass
passwd alice newpass
login alice
oldpass
login alice
newpass
passwd selfpass
login alice
newpass
login alice
selfpass
passwd root hacked
login root
hacked
login root
newroot
passwd alice resetpass
login alice
resetpass
logout
EOF
)"
)"

assert_count_at_least "$log_file" "密码不匹配" 3 "old passwords stop working after passwd"
assert_contains "$log_file" "alice:/" "regular user can log in after password change"
assert_contains "$log_file" "无权限" "regular user cannot change root password"
assert_contains "$log_file" "root:/" "root can log in with the changed password"
assert_not_contains "$log_file" "错误指令" "passwd command is recognized"
assert_not_contains "$log_file" "Segmentation fault" "passwd flow does not crash"
