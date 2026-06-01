#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs default_users "$(cat <<'EOF'
Y
root
root
users
login usr1
usr1
users
logout
EOF
)")"

assert_contains "$log_file" "[name]root [parent]root" "root user is initialized"
for i in 1 2 3 4 5 6 7 8; do
  assert_contains "$log_file" "[name]usr$i [parent]root" "usr$i is initialized"
done
assert_contains "$log_file" "usr1:/" "usr1 can log in with default password"
assert_not_contains "$log_file" "用户不存在" "default users are persisted in user table"
assert_not_contains "$log_file" "密码不匹配" "default user password works"
