#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs text_with_spaces "$(cat <<'EOF'
Y
root
root
create note
open note rw
write note 0 hello world
append note  from append
read note
logout
EOF
)")"

assert_contains "$log_file" "hello worldfrom append" "write and append preserve text after their fixed arguments"
assert_not_contains "$log_file" "错误指令" "text with spaces remains on the current command line"
