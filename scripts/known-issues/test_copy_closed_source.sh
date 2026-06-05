#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs copy_closed_source "$(cat <<'EOF'
Y
root
root
mkdir dst
create a hello
copy a dst
cd dst
open a r
read a
logout
EOF
)")"

assert_contains "$log_file" "hello" "copy reads a closed source through internal IO"
assert_not_contains "$log_file" "文件未以读模式打开" "copy does not depend on the source open table"
