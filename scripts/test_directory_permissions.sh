#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

log_file="$(run_fs directory_permissions "$(cat <<'EOF'
Y
root
root
mkdir shared
create shared/inside visible
chmod 604 shared/inside
chmod 701 shared
login usr1
usr1
cd shared
dir
open inside r
read inside
create denied nope
login root
root
cd /
chmod 700 shared
login usr1
usr1
cd shared
login root
root
cd /
cd shared
dir
logout
EOF
)")"

assert_contains "$log_file" "visible" "execute-only directory permits lookup of a known readable file"
assert_contains "$log_file" "共读取7字节" "known file can be read through an execute-only directory"
assert_count_at_least "$log_file" "无权限" 3 "directory read/write/execute permissions are enforced"
assert_contains "$log_file" "[type]FILE [name]inside" "root can still inspect the protected directory"
assert_not_contains "$log_file" "[name]denied" "write without directory write permission does not create a file"
assert_not_contains "$log_file" "错误指令" "directory permission scenario uses recognized commands"
assert_not_contains "$log_file" "Segmentation fault" "directory permission flow does not crash"
